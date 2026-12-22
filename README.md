# Space trucking

Fly a small freight ship by hand in one fictional solar system. You load the cargo, plan when to brake, dock the ship and find the person who can sign for delivery.

**The game is in design.** There is no build to run yet. The first prototype will test whether it is fun to lift off, fly a few kilometres and land on a pad with no flight assistance.

## The first flight

Start in the cockpit on an airless planet. Apply thrust to lift off. Release the control and the ship keeps moving under gravity. To land, you have to cancel your sideways motion and slow your descent before the landing gear reaches the surface.

The drive can supply thrust for the whole trip. The pilot and ship still have to withstand the acceleration. On a long trip, you may need to start braking halfway to your destination.

## Design notes

- [Playable milestones](docs/roadmap.md) set a flight or job to complete at each stage.
- [Flight and world design](docs/flight.md) covers controls, gravity and journey times.
- [Ship systems](docs/ship-systems.md) describes an optional cold and dark start.
- [Freight operations](docs/freight.md) follows a pallet from the warehouse to a signed receipt.
- [Engine architecture](docs/architecture.md) explains how to run physics independently of rendering and test cockpit decisions without a GPU.

The target platforms are macOS, Linux and Windows. We plan to use C++20, CMake and SDL3 for a custom engine. See [project conventions](AGENTS.md) for writing and development guidance.
