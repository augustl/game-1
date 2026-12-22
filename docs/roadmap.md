# Playable milestones

First, find out whether manual takeoff and landing are fun. One ship, one pad and one airless sphere are enough to answer that question. The [flight playground](../README.md#first-flight) is ready for playtesting. The other milestones are planned.

## 1. Flight playground

**Fly a few kilometres and land back on the pad.** A hard impact can destroy the ship. The pilot can reset immediately and try again.

1. Simulate one ship and one sphere without a window. Test gravity, free fall, coasting, rotation, touchdown and impact.
2. Draw the sphere, grid, pad and cockpit instruments from a single snapshot. Check altitude and the horizon at several points on the sphere.
3. Try the [flight controls](flight.md#controls). Compare two ways to control rotation with the mouse. Test a short hop, a sideways approach and a long braking manoeuvre.
4. Run the [two-loop experiment](architecture.md#the-two-loop-experiment). Check that physics continues during a slow frame and measure how long a control input takes to appear on screen.

The ship starts ready to fly. A later experiment can add a separate [cold and dark start](ship-systems.md). Keep quick resets for flight tests.

## 2. Orbital flight

**Reach orbit, complete a revolution and land.** Add planetary rotation and show the predicted flight path. Mark the highest and lowest points and any expected surface impact. Measure orbit drift over many revolutions. Compare the prediction with the path the ship follows with its engines off.

## 3. Station rendezvous and docking

**Launch, meet a moving station, dock and undock by hand.** Put the station in low orbit. Show relative velocity, when to brake and how to line up with the port. The pilot must bring the docking hardware into contact.

## 4. Solar system

**Fly from home orbit to the moon and back.** Add a star, a moon and prescribed orbits. Check that the ship keeps its motion as it moves between reference frames. Fly several routes at different orbital positions before choosing distances and cruise time controls.

## 5. One complete freight job

**Deliver one pallet and get paid.** Leave the cockpit, load and secure the pallet, fly it to another depot, unload it and get a signed receipt. Save and resume during loading to check that the pallet stays in place.

Start with one forklift, one short route and one recipient. Try the [other freight procedures](freight.md) once the routine job works.
