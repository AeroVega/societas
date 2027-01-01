# Roadmap

What is still to be built, in a loose order, without dates. The direction it serves is in [docs/vision.md](docs/vision.md). The next pull requests in detail, with what each depends on, are in the [Simulation First report](docs/sprints/simulation-first.md#the-next-pull-requests).

Work goes to `main`. The earlier game is frozen on `archive/game-era`.

## Immediate playtest priorities (January 1)

- **Terrain believability is a major engineering workstream, not asset polish.** Reproduce the steep village, straight mountain road, uphill river, floating cliffside dock and missing hillside building cases. Establish shared terrain constraints (slope, elevation, water level, buildable footprint and path cost), then fix sites, infrastructure and their rendering at the source. Preserve historical simulation independence from the camera. Prioritize this workstream after consolidation.
- **Time pacing:** play-test the speeds and the Chronicle strip ([Time and the Chronicle](docs/sprints/time-and-chronicle.md)); set what "mattered" means from what people wanted to hear.
- **One mode:** Chronicles becomes the only way on from the age of life, once the environmental experiments have a place inside it ([the transition](docs/sprints/time-and-chronicle.md#one-mode)).
- **Cartography:** offer a flat 2D thematic map option; restrict close zoom while thematic layers are active, with full orbit-to-street zoom in true color.

## 1. Find your way through a world

- Names, marks and roads that thin out with distance, so that from orbit you see a planet, from a region the shape of its settlement, and close up a place.
- A planet-scale view of history: where peoples lived and moved, drawn on the land, with a year you can slide ([the Historical Atlas](https://github.com/AeroVega/societas/pull/168) is a start).
- Regions as places in their own right, with a character, a population and a story.
- Ways to follow something: a people, a road, a river, a family of events.

## 2. Understand what happened

- Events that say what they grew from and what they led to, told in order of how much they changed.
- Comparisons: two regions, two peoples, this world and the same world under other conditions.
- Peoples and institutions with histories of their own, not only settlements with figures.
- Voices that tell what people made of it.

## 3. Histories that differ

- A slow first age, with people spread widely before they farm, if the [Dawn of Peoples](docs/sprints/dawn-of-peoples.md) is adopted.
- Fuller causes for what institutions, cultures, people and chance do beside geography.
- Worlds that go different ways: some never farm, never unite or never industrialize, and the record can say why.
- Technology that arises, spreads, is refused and is lost from experience and contact ([the technology web](docs/technology-web.md)).

## 4. A land that looks real close up

- Cliffs, steep coasts and volcanoes shaped like the real ones.
- Houses, roads and harbours that take the ground as it is, instead of standing in straight rows along a cliff edge.
- Settlements that show their history: what was built first, what burned, what was left.
- Forest with height in the middle distance.

## 5. Worlds worth sharing

- Keep a place, a moment or a whole history, and return to it.
- A camera for pictures and films of a frozen world.
- Experiments: branch a world, change one condition, and compare what follows.
- Accessible controls, sound and settings; easier releases.

## 6. A planet with a deeper past

- Continents that drift through geological time, and lakes that find their own level.
- Complex life and its extinctions, once the simulation can show their causes.
- The seven legendary biomes still to be built, once Connie has judged the first two.

## Always

- Same seed, same history, wherever the camera was.
- Keep fast time true as worlds fill.
- Use Level 8 on Laconia for calibration and preserve earlier [research station](docs/research-station.md) evidence. Never let a measurement change the simulation by itself.
- Watch people who have not read these pages use it.
