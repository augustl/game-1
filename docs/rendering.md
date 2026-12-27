# Working on the renderer

**Start with the slow view. Find which passes it runs, then measure what happens when you remove one piece of work.** The opening forklift view, the walk up the aisle and the pilot seat can all show the same ship. They have very different costs. The biggest gains came from skipping entire views and separating work that changes at different rates.

## Find the code that draws a pixel

SDL draws a rectangle across the scene. The fragment shader constructs a ray for each pixel. In the warehouse, [`box` and `inRay`](../shaders/freighter.glsl) intersect that ray with solids. The shader keeps the nearest hit in `scene.t` and can skip assemblies behind it. It also creates paint, seams and bevels. The [lunar terrain](../shaders/moon.glsl) instead searches along the ray for the first crossing of a height field.

This explains why a warehouse can be slow even when all its data fits in memory. Every pixel that reaches a row of shelves can pay for many intersection tests. Test nearby occluders first. A bound around a moving assembly must enclose its full travel, including protruding parts.

Follow the view flags from [`prepare`](../src/prepare.cpp) to `pass` and `first` in [`render`](../src/render.cpp). These are the main draws, in order. The names are build targets.

| View | Targets | What crosses the boundary |
| --- | --- | --- |
| Bay with the flight deck hidden | `warehouse` | No deck pass or landscape bake |
| Bay with a sight line into the deck | `deck` → `interior` | Deck colour and distance in metres. Zero leaves the aisle visible |
| Seated ship view facing out | `cabin` → `planet` | Opaque cabin pixels and a mask for clear glass |
| Ship chase | `terrain` → `chase` | Background colour and distance for the hull, glass, exhaust and dust |
| Service lock | `wash` | Separate path with the ship’s surface film |

**Check the camera as well as the player’s location.** Looking aft into the bay can select the bay path from the seat. A visible HOLD monitor can see a forklift behind the pilot. The optional `feeds` pass uses the warehouse data even when the main camera uses flight data. Home in the lunar sky is a [shaded sphere](../shaders/globes.glsl). Seeing it does not run the practice planet’s weather and terrain passes.

**Check cloud motion and alignment with `./run --transfer-smoke`.** Compare `build/transfer-clouds.png` with `build/transfer-clouds-later.png`. Only the weather clock advances ten minutes. At 110 km above Home, `transfer-clouds-globe.png` and `transfer-clouds-local.png` show the same instant from the same camera. Look for the same banks and gaps over the coast. The local view adds cloud depth, shadows and atmospheric haze.

## Refresh the title page

**Run `./run --title-shots` to capture the orbital sunrise and the sunset above the clouds.** The [camera setups](../src/main.cpp) point away from the ship and hide the HUD. Inspect `build/orbit.png` and `build/sunset.png` before replacing the two stills in the browser demo.

With `cwebp` installed, run these commands from the project root. The browser crossfades the WebP files without starting the game.

```sh
for shot in orbit sunset; do
    cwebp -q 94 -m 6 "build/$shot.png" -o "web/$shot.webp"
done
./run-web --build-only
```

## Measure a change

**Check the dust from both sides of the windshield.** Run `./run --dust-smoke` and compare `build/dust-quarter.png` with `build/dust-lights-off.png`. Only the headlight setting changes. Check the beams and pod lights in `build/dust-low.png`, then check visibility from the seat in `build/dust-headlights.png`. Use the lunar benchmark for frame times.

1. Run `./run --lunar-bench` before and after the change with other GPU work idle. Record the revision, GPU and printed output size. Keep the scene pixel budget fixed. On a high-density display a 1280 × 720 window can present 2560 × 1440 pixels while tracing 1920 × 1080 rays.
2. Compare the median of three runs per view. [`timeFrames`](../src/main.cpp) warms up six frames, waits for GPU idle, times 30 frames with vertical sync off and waits again. This measures rendering throughput, including CPU rendering work and presentation. It excludes simulation and scene preparation. Individual passes need separate timing.
3. Compare parked views with pans. A parked view repeats one prepared scene. A pan forces a cabin redraw every frame. Neither exercises a moving ship crossing a terrain map boundary. For a hitch, time the first doorway crossing, view switch or map refresh separately. For input delay, use [`./run --smoke`](../README.md#build-and-test).

### What moved the frame time

Each cell shows the median of three runs in milliseconds per frame on an M1 Pro using Metal, with 2560 × 1440 output and a 1920 × 1080 scene. We added the two pans to the earlier benchmark for this comparison. The middle column records the split renderer before integration with the live cargo monitors and swivelling seat. Recheck the current build before setting a budget.

| View | Before split (`ff36f24`) | Split and cache | With monitors and seat (`a821ac1`) |
| --- | ---: | ---: | ---: |
| Forklift cab | 11.4 | 10.4 | 10.6 |
| Aisle at stairs | 11.6 | 9.8 | 10.2 |
| Aisle facing seat | 26.7 | 9.7 | 10.6 |
| Pad 01 parked | 18.3 | 8.5 | 8.4 |
| Pad 01 pan | 18.2 | 10.2 | 10.8 |
| North Ridge parked | 25.7 | 8.4 | 8.5 |
| North Ridge pan | 25.7 | 12.7 | 12.8 |
| Liftoff in dust | 17.2 | 12.9 | 13.1 |
| Crater | 17.6 | 12.3 | 12.4 |

The aisle and pan gains survived a full redraw. Cabin reuse alone cannot explain them. The change also tightened bounds, changed terrain sampling and reduced haze samples on short paths. Earlier, moving the forklift lenses to visible 192 × 108 feeds and separating the warehouse floor from the deck cut the opening view from about 52 to 14 ms at 1080p (`c96567a`).

**Use temporary shader edits to locate a cost.** Before the split, bypassing depot geometry helped North Ridge much more than Pad 01. Replacing ground paint with a flat colour helped the crater view but barely moved the aisle. Bypassing warehouse lighting still left the aisle facing the seat slow. Removing code changes what the compiler can optimise and which surfaces win. Avoid adding these savings together or assuming the same costs after a split.

## Check the boundaries that can fail silently

**Shader builds and bindings.** [CMake](../CMakeLists.txt) compiles GLSL to SPIR-V for Vulkan. On macOS, SPIRV-Cross translates the same SPIR-V to Metal. Edit the GLSL. Each `fragment_shader` target defines its own `VIEW_*` symbol. For example, [warehouse.frag](../shaders/warehouse.frag) builds `feeds`, `warehouse`, `deck` and `interior`. Add shared includes to every affected target’s dependencies or incremental builds can run old code.

- Match the C++ `Float4` array to [camera.glsl](../shaders/camera.glsl). The shared prefix ends at `wetArc`. The next slot is either `truck` or `dustLow`. Check indexed writes and the cabin cache exclusions whenever a field moves. A size assertion cannot catch two fields changing places.
- SDL binds the draw source at sampler zero. The remaining samplers follow the order in `load`. In a second pass the source is the previous layer, so the [instrument sheet](../shaders/instruments.glsl) moves to `FACE_BINDING`.
- Keep pixel centres, zoom and ray direction consistent across both passes. Read the intermediate image with `texelFetch` and blending off. The deck and chase paths store half-precision distance in alpha. Filtering across an edge invents a surface. Check the doorway floor and header for flicker where depths nearly tie.

**A stale gauge or frozen camera.** The display can [skip snapshots](architecture.md#from-input-to-image) and miss a one-tick request to redraw. Make reuse depend on the inputs visible in the current snapshot. The renderer still builds [instrument vertices](../src/hud.cpp) on a cache hit to catch changes that leave the camera uniforms untouched. It skips drawing the sheet and cabin. A visible freight monitor disables reuse because the feed can change independently. Check for the same dependency when adding a live texture.

To test reuse, prime the cache with a parked cockpit. Capture the next frame normally, then clear `d.cabinInputs` in a temporary test and capture that same frame again. Compare the two images pixel for pixel. Change one input between priming and capture. Try a reading, a hand position, a light and a tower worker’s position. The worker should move behind the glass while the cabin stays cached. Also check the first frame back from chase.

**Missing objects or clicks.** Check the [doorway and cargo monitor tests](../tests/departure.cpp) and [forklift monitor tests](../tests/dispatch.cpp). A visibility test that rejects a sliver of visible glass can leave old pixels on screen. Try a wide window, zoom, a turn across the sill and both ends of a moving control’s travel. When moving a switch, update its picking transform as well as its shader geometry.

**Steps in smooth terrain.** Lunar height uses two bytes per sample. Hardware filtering can round the high byte before decoding. Gather the four neighbours, decode each height and interpolate in floating point. Check a low view across a crater rim and a camera below the reference sphere. Collision still uses the [original terrain function](../src/terrain.cpp).

Run `./test` for headless checks. On macOS, run `./run --render-smoke` and inspect the affected images in `build/visual/metal/`. Useful pairs include `stair-entry.png` and `aisle.png`, `dock-cam.png` and `no-signal.png`, and `crater.png` and `floor.png`. Reserve [Vulkan comparison](../README.md#check-vulkan-on-a-mac) for CI, release checks or a Vulkan issue.

## When the world grows

Use real sight lines to limit work. The cargo bulkhead hides the flight deck while the pilot walks up the aisle. The ship, cargo and controls keep operating behind it. Keep visibility and pose decisions in `prepare` and GPU resources in the renderer. If repeated buildings or people make intersection tests dominate, try the [rack comparison](architecture.md#experiment-for-larger-environments) before choosing a new geometry pipeline. If lighting dominates, measure shadows and haze separately before baking either.
