# Working on Space trucking

Read the [project overview](README.md) and the design notes for the area you change. Keep the first playable flight small. The roadmap separates that flight from later features.

When the user says “make it so” to start an agreed plan, use the [make-it-so skill](.agents/skills/make-it-so/SKILL.md). Handle routine decisions yourself. If new evidence changes the plan, pause the affected work and ask the user before changing course.

## Lead with the result

Use the inverted pyramid for documentation, commit messages, review notes and status updates. Give the reader the outcome or decision first. Explain why it matters next. Put supporting detail and alternatives last. A reader who stops after the first paragraph should still know the main point.

- Give each page and section a clear purpose. Use headings that help readers find an answer.
- Use plain technical English. Prefer active verbs, short sentences and one term for each concept. Use exact technical terms when they help. Treat Simplified Technical English as guidance and let the text sound natural.
- Say who does what. For example, “The pilot must secure the pallet before takeoff” tells the reader more than “Cargo security is a prerequisite.”
- Distinguish working features, design decisions and ideas to try. Explain a constraint where it affects the reader.
- In a procedure, state the goal and prerequisites first. Keep the actual steps in the order the reader performs them.

Use the [commit skill](.agents/skills/commit/SKILL.md) for commit messages and requested commits. Check local Markdown links when editing documentation.

## Keep the game easy to follow

Use plain data and functions. Keep one owner for game state. Test simulation rules in `update` and display decisions in `prepare` without a window. Keep platform calls and GPU resources outside both functions. See the [engine design](docs/architecture.md) for the snapshot contract.

Make the simplest change that meets the current milestone. Measure a performance problem before introducing a more complex data structure.
