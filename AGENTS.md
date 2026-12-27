# Working on Space trucking

Read the [project overview](README.md), the [core game design rules](docs/game-design.md) and the design notes for the area you change. The [roadmap](docs/roadmap.md) separates playable features from plans.

When the user says “make it so” to start an agreed plan, use the [make-it-so skill](.agents/skills/make-it-so/SKILL.md). Handle routine decisions yourself. If new evidence changes the plan, pause the affected work and ask the user before changing course.

## Lead with the result

Use the inverted pyramid for documentation, commit messages, review notes and status updates. Give the reader the outcome or decision first. Explain why it matters next. Put supporting detail and alternatives last. A reader who stops after the first paragraph should still know the main point.

- Give each page and section a clear purpose. Use headings that help readers find an answer.
- Use plain technical English. Prefer active verbs, short sentences and one term for each concept. Use exact technical terms when they help. Treat Simplified Technical English as guidance and let the text sound natural.
- Say who does what. For example, “The pilot must secure the pallet before takeoff” tells the reader more than “Cargo security is a prerequisite.”
- Distinguish working features, design decisions and ideas to try. Explain a constraint where it affects the reader.
- In a procedure, state the goal and prerequisites first. Keep the actual steps in the order the reader performs them.

Use the [commit skill](.agents/skills/commit/SKILL.md) for commit messages and requested commits. Check local Markdown links when editing documentation.

## Let the machine behave like the machine

**A control does what its label says, even when the player uses it at the wrong time.** Never steer the player toward the expected sequence by ignoring an input, correcting a mistake, or doing another step for them. Let the player discover the consequences and operate the controls to recover.

Base each restriction on a specific physical limit, a safety interlock the equipment actually has, or a real access control. Keep work orders and job completion separate from equipment operation. Show actual equipment state on the instruments. Avoid generic readiness lamps that tell the player whether they followed the planned sequence. Test what happens when the player skips a step, reverses it or acts out of order.

**Scenarios set the starting conditions in an open world.** Set the player's location, equipment, cargo and phone records at the start. A pilot can change course, leave a job unfinished or use a different vehicle. Use the same equipment rules in every scenario. Check that a detour changes neither the waybill nor the agreed destination.

Vehicle docks can read the operator licence. Keep all other phone data independent of ship and depot systems. The handset displays its own assignment and user input. Put live readings on the equipment that measures them.

For example, SHUT closes a clear cargo hatch whether the bay is empty or the pallet is loose. Forks in the opening can block the shutter. Closing it leaves the locks alone.

## Keep the game easy to follow

Follow the [C++ subset](docs/cpp-subset.md) and run [`./lint`](lint) for C++ changes. Fix every diagnostic before handing off.

Use plain data and functions. Keep one owner for game state. Test simulation rules in `update` and display decisions in `prepare` without a window. Keep platform calls and GPU resources outside both functions. See the [engine design](docs/architecture.md) for the snapshot contract.

For rendering work, read the [renderer notes](docs/rendering.md) for the pass map, measured costs and checks for stale images.

On macOS, check rendering changes with a focused native smoke test or `./run --render-smoke`. Inspect the affected Metal captures. Reserve [`./test-vulkan`](README.md#check-vulkan-on-a-mac) for release checks, CI or investigating a Vulkan issue. Skip it during routine iteration.

Make the simplest change that meets the current milestone. Measure a performance problem before introducing a more complex data structure.
