# What Societas is

*Set by Connie's playtest of January 1, 2027. This page decides the product's direction. Where an older document, plan or comment disagrees with it, this page is right and the older one is evidence of what was tried.*

**Societas is an explorable alternate-history simulator.** You shape a planet, let its world and its civilizations evolve, and then go and see what emerged and why. It is not a city builder, a god game with an economy, or a list of things to do.

## What matters

1. **The large planet is the magic.** One continuous zoom runs from orbit to a village street over a world that is all there and all alive. Managing every village is not the point.
2. **Geography and geology shape history deeply, and not alone.** Cultures, institutions, particular people and chance matter beside them. No history is decided in advance: a world may farm early or late, unite or splinter, industrialize or never.
3. **Attention is the scarce thing.** The world should lead the eye to what is worth seeing, at every distance, and then get out of the way. It must not flood anyone with incidents or hand out obligations.
4. **Every event can be understood.** What happened, where, to whom, what it grew from and what it led to. If the simulation cannot say why, the game does not make a reason up.
5. **The world is beautiful and has wonders in it.** Legendary beasts and biomes stay rare, and stay unannounced until someone finds them.
6. **Detail goes where it is seen.** The computer's effort is spent on what is visible and useful. Where the camera stands never changes what happens.

## What it is not

These are retired as product requirements: Mana, Acumen, goals, promises, challenges, quests, reward loops, powers as a way to manage societies, and other conventional game mechanics. Nothing new should be built on them. Their code is still here behind a setting, and [the sprint report](sprints/simulation-first.md#what-stays-what-retires-what-is-rebuilt) says which of it goes, when, and what has to be kept from it.

## The two halves

- **Making a world.** The worldbuilder, the geology, climate and living things, and the age of life stay as they are in purpose: you shape the conditions.
- **Chronicles.** Once people live there, you watch, go places and find things out. Time runs as fast or slow as you like.

**Sandbox** stays for now as a place to change conditions after people arrive and see what follows.

## Not decided

**What, if anything, a person may change after the age of life.** Watching is the default. The alternatives are experiments to be run and judged by play, not features to be assumed: changing environmental conditions, directing inhabitants, or branching a history to compare two. They are set out in [the sprint report](sprints/simulation-first.md#what-may-be-changed-after-the-age-of-life). Until Connie decides, do not delete a useful environmental control, and do not build a new one into Chronicles.

**Whether the experimental early peoples become the game's own.** The [Dawn of Peoples](sprints/dawn-of-peoples.md) is in the code and off.

## Kept from before

- Start from the real science, and record deliberate simplifications with their reasons.
- People learn from their own experience and contact. Nobody is given an ideology, and there is no technology tree to climb.
- If it matters, the world shows it. Never animate something the simulation says did not happen.
- The simulation core does not depend on Godot, gives the same history for the same seed, and is covered by native tests.
- Nobody in the world knows they are watched.
