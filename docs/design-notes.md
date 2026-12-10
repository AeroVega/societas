# Societas design notes

Dec 2, 2026 · @Connie

## The pitch

Societas is a real-time god game on a planetary scale, spanning billions of years from a lifeless rock to a modern civilization. You shape the planet, and life, culture and history grow out of what you built, in the spirit of *Guns, Germs, and Steel*.

- **The planet is fully customizable:** hot, cold or Earth-like, with control over oceans, distance from the sun and orbit.
- **Geography drives everything:** the shape of continents, oceans and climate decides how life evolves, how easily a society progresses, how its culture forms and which cultures come to dominate.
- **Zoom from sandbox to surgical:** you can stay zoomed out and hands-off, or make precise tweaks to one region or climate to nudge the story.
- **Real time, not turns:** the simulation runs while you watch and intervene, with variable time speed (fast through geological eons, slow once civilizations appear).
- **An invisible god:** your actions leave fingerprints on culture, so a flood you cause can become a sacred myth that shapes behavior, but nobody ever learns you exist or worships you. No shrine to God Connie.

## Core pillar: everything happens through geography

Every power the player has works through the physical world. You shape the stage, never the actors, and every new feature is tested against this rule.

- **What changes is what the world means:** a mountain range is a barrier to migration early on, a source of copper later, and a coal field that sparks an industrial revolution after that.
- **Economics through geography:** where resources sit, which trade routes the terrain allows, and who gets fertile land shape the economy, and culture and ideology grow out of that.
- **No placing ideologies:** you never choose where communism or capitalism appears. Politics emerge from the conditions you set.
- **One earned exception:** rewards may cut the corner with more direct influence on a society (see Scoring, rewards and consequences), but only when the player has earned them.

## Timeline and chapters

A new game starts on a barren rock, and each stage of life is earned before the next appears. A human society is a reward far down the timeline, not level one.

1. **Barren rock:** sandbox shaping of oceans, sun distance and planetary makeup, with odds of life forming (Dec 8, 2026: the odds of life are replaced by a reading of how hard life will be; see "Owner decisions, Dec 7, 2026").
2. **First life:** get life to appear at all.
3. **Multicellular life:** tune the climate so evolution can proceed.
4. **Early intelligence:** keep the climate stable enough for a thinking species to emerge.
5. **Society and onward:** civilizations rise, and the planet's geography shapes who leads.

**One continuous game.** Fast-forward carries you between milestones, rushing time until something interesting happens (first cells, a mass extinction). Later starting points unlock as you play, but they are drop-in points on the same timeline, like chapter select in a story game, not separate mini games.

**Keep the opening a hook, not a chore.** The early eons must not become a two-hour grind every new game. Ideas so far: treat them as a tuning puzzle with live odds, fast-forward to milestones, and let veterans start at later chapters.

**Decided, and superseded Dec 8, 2026 by a hardship reading (see "Owner decisions, Dec 7, 2026"): the opening is a habitability puzzle with live odds.** You shape oceans, orbit, sun distance and continents, and the globe lights up where life is most likely to start (warm shallow seas, stable coasts, vents), with a readout that says why. Raise the odds, press play, and fast-forward to first life. A good setup gets there fast, so the opening stays a hook, and it tests the climate model as soon as it exists.

Two other ideas to revisit as the gameplay narrative and mechanics take shape:

- **Planting the story (stronger of the two):** early shaping quietly seeds what comes due later, like hot spots, plate boundaries, ocean basins and ore. Those physical consequences carry into Part 2. The eon film is where the game explains how Part 1 choices shaped the starting conditions. Once Part 2 begins, show the consequences through play rather than calling out edits the player already made. Keep the planetary timeline out of Part 2’s sidebar. Keep the people’s Chronicles and their lived history available.
- **Eon-scale crises:** the early eons get their own emergencies, like a runaway ice age or greenhouse, rescued by moving a continent off a pole or opening a volcano. It brings the crisis loop into the opening, but needs a carbon and ice model on top of the climate layers.

**Decided Dec 3, 2026: the early eon is a design phase.** The player crafts the planet exactly as they want it. ~~When first life appears, many of the planetary settings lock in as the game moves into the next chapter.~~ Superseded Dec 4, 2026: the settings lock when the player commits (below).

### Two parts: worldbuilding, then intelligent life

Decided Dec 4, 2026 and prototyped: the player no longer manages every biological era.

- **Part 1 is worldbuilding.** The player shapes the planet, its orbit, spin, star and moon, for as long as they like, or starts from a preset or seed. The world sets the difficulty and plants the conditions later stories grow from.
- **The commit.** When ready, the player reviews the complete list of what will lock and chooses **Begin the age of life**. Everything planet-defining locks then: continent-scale shape, planet size, orbit, day, tilt, star, moon, total water and the air's makeup.
- **The eon movie.** The billions of years between play as a guided film: the world as built, first life, oxygen, life coming ashore and spreading, the first tool users. Each milestone has an age, a place and a cause; the camera tours them; the player can pause, continue, skip and replay. The times and places come from the simulation; the camera, timing and wording are authored. A hard world adds a beat for each hardship the survey found dominant, before the first tool users; the film's length follows Time; it closes on the Part 1 dials with the story behind each, and the planet's timeline does not carry into Part 2's sidebar ([The Hard World's Film](sprints/the-hard-worlds-film.md)).
- **Part 2 begins with the first tool-using species.** The player names it and learns how the world shaped where it arose and what it inherits, including at least one choice the player made.
- **Powers in Part 2 are local and paid for.** The player may only watch, or spend mana on local weather (sprint 5: rain over one region; sprint 6 adds clear skies, holding the rain back). The society answers the weather, not the player. Mana comes from the society's history: the first harvest is the first award. Sprint 10 brought terrain back as a land tool and a salt tool; the rest of the toolbelt is still to come.
- **Detail where the species has been.** Close-up landscape renders only in regions the species has discovered, generated from the place and the seed so it is the same on every visit.

### The first society loop: what a people is made of

The first society model answers the open question below only as far as the current loop needs. It added no culture, ideology, technology or individuals (Knowledge Travels later added practices, beliefs, speech and rule; see below); its parameters are in the technical design's decision log.

- **A people is groups on the land.** A group is the people living in one cell of land, about 28 km across: how many they are, the food they have stored, and how they live, by gathering or by farming. A band of foragers holds a hundred or two; a farming valley can hold thousands.
- **Food comes from the world.** Wild food follows the land's plant growth, with more by rivers and coasts; fields follow the warmth and the rain; floodplains follow the river. Every year's weather moves all of it, and the weather's swings follow the local climate: dry lands swing hardest.
- **They learn to sow once.** The first harvest of wild grain (sprint 5's moment) teaches the whole people to farm where the land suits it. Farming feeds far more people on the same land, stores food against a bad year, and makes each bad year hurt more.
- **They live by four rules.** Well fed, they grow, until their land's food per person falls near what they need; crowded, some leave to found a new place nearby; hungry for long, some leave for better land farther away; starving, some die. A people can shrink but never dies out.
- **Trouble is forecast, not scripted.** A dry year, a flood, a cold year or a people outgrowing its land shows first on the land (pale fields, a river low or high, an orange settlement), then as a warning on the interface with its cause and what the weather could do, then as hunger. It comes from the weather and the people's own numbers, never from a timer.
- **The player only changes the weather.** Rain and clear skies, paid for with mana, change what falls on the fields and what runs down the rivers, with costs downwind. The people never learn anyone did it.
- **Mana comes from their history.** Moments they would remember: the first harvest, the first village by a river, the first to settle beyond the homeland, a thousand people and more, hard times lived through, a generation without hunger. Never enough to fix everything.
- **The scoreboard measures this people.** Population is everyone; prosperity of the poorest is the food the worst-off place has for the year ahead; happiness is how secure food has been over the last five years. Planetary conditions keep their own names.

### Peoples that geography sets apart

The first society model extends to distinct peoples. Its parameters are in the technical design's decision log. Geography decides who has what, who can reach whom, and what happens when they meet.

- **Land has a cost to cross.** Every place takes days to cross on foot or by boat: more in mountains, desert and cold, less along rivers; a shore is a short paddle, open sea a crossing few dared. Everything about peoples follows from these costs.
- **A people is the groups that stay in touch.** Groups linked by short routes are one people, however long the chain. A cluster cut off by a mountain range, a desert, a strait or plain distance for a century, and living differently for fifty years, becomes a people of its own, with a name from the world's own sound (the player may rename it) and a way of life from its land: river farmers, farmers of rain-fed fields, herders of dry grassland, fishers of a coast, hunters and gatherers. Nobody places a culture.
- **Contact follows from what each has and lacks, and the way between.** Salt (from coasts and salt lakes) keeps stores; food goes from plenty to hunger along easy routes and is eaten on long ones. Hunger beside full stores, on an open route, brings raids, warned of a season ahead: rain on the hungry, before they raid, takes away the reason. A raid burns a place, can drive its people out, and stops trade for a generation.
- **The people speak (living chronicles, built).** A few voices a season, from the simulation's state: what each place's trouble is, as they see it. Many voices about one thing mark the real trouble; now and then a voice misreads it or wants what would harm them, and the record shows why once it is over. Nobody speaks to anyone; nobody prays.
- **The first power over the land: a river's course (built).** The player can move a river into a new channel nearby: it waters new land and dries the old, and its consequences (a flood on the new plain, hunger on the old bed) come due years later and are traced to it in the record.
- **The invisible god's fingerprints (built, one rule).** An act that turns a people's fortunes (a rain that kept hunger away, a river that came or left, a deadly flood nobody stopped) may become a story they tell about the rain, the river or the valley. A story changes one thing they do: where they settle. Stories travel with a people that splits off. Nobody learns anyone did anything.

### From bands to towns: four sprints (built Dec 7, 2026)

Four sprints extended Part 2 together; their parameters are in the technical design's decision log and their reports in `docs/sprints/`. Each follows one pillar: if it matters to the player, the world shows it, and what moves on the land follows real state.

- **Before the First Village.** Part 2 opens on mobile bands, not villages. A band lives season to season on what it gathers, fishes or herds, and invests what it can spare in shelter, a hearth and stores; a camp that weathers a lean season can afford to become a village. Where it moves, what it leaves in a cache and when it settles follow its land, weather and luck. Bands and camps neither trade nor learn practices: those begin with the village.
- **Rivers That Matter.** A river is a road where its water can carry a boat: deep enough in that season, gentle enough to pull a load back up. Rapids, dry beds and steep reaches stop the boats; goods then change to a road at a village, find another supplier or stop. Moving a river or shaping the land changes which ways are open.
- **A Living Town.** A village shows its season of goods: what its harbour landed, what it made, what it drew from its stores when a storm closed the sea, and where its hands went instead. Carts, porters and the crane move only for goods that really moved.
- **Knowledge Travels.** Villages work out practices from their own trouble or hear of them along open routes, rivers included, and take them up only where they fit. A people's beliefs, speech and way of deciding grow from what befell it and whom it met.
- **The weather's reach bounds the opening.** The opening's groups settle only within the known land's farthest reach, so every trouble they meet is one the player's weather can answer. This is a merge decision; widening the known land later should widen it too.

### A wider world and breathing room

The opening’s 1,500 km known-land reach is an opening limit, not the size of Part 2. Over a long game, let societies extend their known world through travel and contact. The player should eventually be able to zoom in anywhere on the planet and see what is happening there. Known and occupied are different: a forest, coast, or ocean can be explorable without a settlement.

Keep time in the player’s hands. Fast-forward is useful through quiet stretches, especially early on. Give players a slow pace that leaves room to watch a busy harbor or explore a region in the middle and late game. Do not force a slowdown or a camera move because something happened elsewhere. Local playback can help with what the player inevitably misses.

**Normal Part 2 speed range.** The slowest unpaused speed is one simulated second per real second. Cap normal fast-forward at one Earth month per real second, using Earth units rather than the current planet’s month or season. Developer mode may keep higher speeds for testing. The eons film and local history playback have separate pacing. Check the live presets in a quiet early camp and a busy later settlement. For the first arrival, playtest one simulated hour per real second as a candidate default, not a settled preset. Check whether a player can follow a full day at the first camp without immediately reaching for fast-forward. Keep the confirmed minimum and cap.

### Capabilities, not a universal ladder

Ages are optional descriptions of recognizable patterns, not mandatory steps, dates, or global unlocks. Start with small bands and make milestones visible through how people live. Later, food storage, seafaring, irrigation, and coordination between settlements can emerge in different orders. Geography creates needs and opportunities; contact can carry knowledge, and local conditions affect whether it is useful. Geography does not predetermine a society’s path.

Earth’s histories can inspire art and examples, but a Western sequence is neither the default route nor the yardstick for success. A maritime network and an inland irrigation society should both be able to thrive without ranking one as less developed. Test two places that develop and remain viable in different ways; a player should recognize the difference from settlements, routes, and daily activity rather than an era score.

## Steering: nudge toward a living planet

Dec 3, 2026, after the first playtest. In the opening chapters, always ask how the game can nudge the player toward a planet that can host life as we know it. A planet on which a society can never develop is a dead end, not an interesting choice.

- **Much tighter limits on the orbit and planet controls.** The engine's ranges (any zone from Mercury to Saturn, eccentricity up to 1/3, tilt up to 180°, days from 6 hours to tidally locked, radius from Mars to 2.5 Earths) let the player stray far from a livable world. The player-facing ranges should sit well inside them, around values that support life.
- **Presets choose the difficulty.** Instead of free sliders, the player picks from preset planet sizes, spins and orbital characteristics. An Earth-like preset is the easy path; harsher presets, such as a small or large planet, a long or very short day, a high tilt or an eccentric orbit, are how a player asks for a harder game.
- **Earth-like defaults.** The default planet starts Earth-like: Earth's sunlight and year, Earth's tilt and day, and Earth's share of carbon dioxide in the air.
- **Nudge, don't block.** Within the allowed range, the game should keep showing the player whether the planet is heading toward or away from habitability, for example through the live odds of life planned for the opening chapters (Dec 8, 2026: the same nudge now comes from the hardship readings, since the planet is always habitable; see "Owner decisions, Dec 7, 2026").

Decided Dec 3, 2026, before sprint 2:

- **Presets on six separate axes:** size, day length, tilt, orbit, year length and oceans each offer three or four presets labelled by difficulty, and an Earth-like button resets them all. Tidally locked is the hardest day-length preset.
- **A small tuning band in play:** presets are chosen at New game. During play the player can nudge each setting only within a tight band around the chosen preset.
- **Geological time speeds:** the barren-rock era gets speeds from 1,000 to 1 million years per second, with the climate in yearly-average mode, so the atmosphere answers sun distance through its real mechanism. Its rates start from the real ones and may be bent for play (see "Science: facts first, then distort").
- **Gravity caps relief:** brushes cannot raise terrain above a height set by surface gravity (about 9 km on Earth, higher on smaller planets), and the inspector says why.

This narrows "the planet is fully customizable" in the pitch: customization stays, but inside a range chosen so that life, and later a society, remains possible.

## Powers scale with the timescale

What you can change depends on how fast time is moving. When millions of years fly by, moving continents is believable; once a civilization is in place, it is not.

| Chapter | Time speed | Your powers |
| --- | --- | --- |
| Barren rock to first life | Eons | Orbit, sun distance, oceans, continents: forgiving and freely available |
| Complex life | Millions of years | Continents harder to move; climate and coastline tuning |
| Early intelligence | Thousands of years | Regional climate, a river's course, a single volcano |
| Civilization | Centuries to years | No continent moves; economic and human-scale nudges through geography |

Later powers must feel like new tools, not lost ones. Ideas for the civilization era, all still working through the physical world:

- **Resources:** reveal a seam of iron or copper, or let a gold rush happen in one region.
- **Fertile land and trade:** open a floodplain or a route at the right moment.
- **Disease:** a plague hits one empire and spares its rival.
- **Climate events:** a failed harvest at just the wrong time, a stable climate that lets a society advance, or an asteroid if you play it adversarially.

### Shaping the young planet

From the sprint 2 playtest, Dec 3, 2026. Connie's changes with the mouse and brushes "felt small. It really did feel small." These decisions give the player a bigger hand in the early eons and replace knobs with events in the world.

**A bigger hand.** All four of these:

- Tools sized for the era: at geological speed, drag whole continents, raise mountain ranges, open seas.
- Planet-scale acts, like a volcanic age that pumps out carbon dioxide or a comet that delivers water.
- Show the ripple: after each change, flash what it caused (a new rain shadow, a shifted current, the odds of life jumping).
- Local wins count (Dec 8, 2026: the first-life framing is superseded; a good place now matters as a first home for the people): life needs only one good cradle, so one perfect warm bay matters as much as miles of average coast.

**Acts instead of sliders.**

- The ocean-level slider is too direct. Water changes through events in the world, which makes terraforming fun and story building rather than knobs, sliders and menus.
- Adding water: icy comets; volcanoes outgassing water vapour over millions of years.
- Removing water: cooling the planet to lock water in ice caps, water drawn into the rock at plate edges, or a hot sky leaking it to space (the riskiest, and how Venus and Mars lost theirs).

**The moon-forming impact.**

- In the very early game, the player can choose to cause a giant impact that makes a moon.
- The player designs the moon they want (its configuration), and the game works out the impact that would make it (body size, speed, angle), then plays it out as an animation so the player sees what must have happened.
- The impact also sets the planet's spin and tilt, so it can replace the orbit and spin sliders.
- A moon matters: big tides make tidal pools (a strong candidate for first-life cradles), it holds the tilt steady (without one the tilt and climate can swing wildly), and its pull slowly lengthens the day.

## Scoring, rewards and consequences

There is one shared scoreboard, and what it rewards is a society that does well for everyone, not just the biggest empire.

- **Population:** how many people the planet supports.
- **Prosperity of the poorest:** how wealthy the society's poorest people are.
- **Happiness:** how content the people are.

**Rewards are rare and earned.** Hitting milestones on the scoreboard unlocks direct interventions that bend the geography pillar, like dropping a genius mind into a society to push it one way or another. They feel special because you can't spam them.

**Consequences push back.** Mistakes in your geography come due: a volcano you neglected finally erupts, or bad luck strikes. With rewards come consequences, depending on how the story unfolds.

**Decided, and superseded for Part 1 on Dec 8, 2026 (see "Owner decisions, Dec 7, 2026"): before a society exists, the same three dials read for the era.** The scoreboard is live from the barren rock. Population is how much of the planet can support life. Prosperity of the poorest is how livable the harshest regions are, so a planet that is lush in one belt and dead everywhere else scores low. Happiness is climate stability. The dials keep their names, with a line saying what each measures right now, and early milestones can earn rewards against them.

### World legacy: a second way to measure a world

The society scoreboard above describes **how people are doing now**. It should not be asked to measure whether the world has had a remarkable history. Those are different questions and can have different answers.

**Direction agreed Dec 5, 2026:** Societas should reward a world for developing a deep, varied and consequential history over long spans of time, regardless of whether any one civilization survives. Civilizations may flourish, divide, migrate, merge, decline or disappear. Their disappearance is not automatically failure, and indefinite survival is not the only successful outcome. The player is not required to rescue every society or preserve one dominant civilization forever.

A separate **world legacy** measure is the leading proposal for expressing this direction alongside present-day wellbeing:

- **Living world:** the current condition of its inhabitants (the existing population, prosperity and happiness measures, subject to their definitions and review).
- **World legacy:** the depth and diversity of the history that has unfolded and remains legible in the world.

Potential ingredients for legacy include meaningful longevity, ecological and geographic diversity, distinct societies and ways of life, relationships and exchange, transformation, adaptation and resilience, and the traces that history leaves behind. These are candidate dimensions, not a final formula. Do not reward raw counts, arbitrary event spam, or collapse for its own sake. Reward consequential developments that can be understood in context and traced to causes.

A young, thriving society may have a healthy living-world score and a modest legacy. An old world whose civilizations have struggled or disappeared may have a rich legacy and poor present-day wellbeing. Neither measure should pretend to answer the other's question. A peaceful world, a competitive world and a world marked by conflict should all be capable of producing meaningful history.

This is a design direction, not a locked scoring implementation. Prototype the dimensions against contrasting worlds before settling weights, thresholds or a single composite score.

### Losing: runaway Venus and Mars

From the sprint 2 playtest, Dec 3, 2026.

- Hard planets can die without the player stepping in. A losing condition is motivation to pay attention.
- Losing is a runaway past a point of no return: a Venus (heat traps water vapour, the oceans boil off and leak to space) or a Mars (ice reflects sunlight, the planet freezes and its air thins).
- The current climate thermostat always pulls the planet back to safety, so real tipping points are needed beyond it.
- Warning signs build first, subtle at the start (steaming oceans, creeping ice, a dial edging to its red zone, then an alarm), so the player can act.
- Not hardcore: the player can load an earlier save. The game saves automatically when the first warning sign appears, so there is always a "revert to last safe point" and the player doesn't have to guess where things went wrong.
- Presets no longer have to be safe: hard presets may produce planets that need saving.

## Platform and core loop

Societas is a PC game with an observe-then-act rhythm: set the planet up, press play, lean back and watch, and step in when something big happens or you choose to make it happen.

- **Platform and controls:** PC, with mouse and hotkeys, RTS-style camera movement and clicking, in the spirit of Age of Empires or StarCraft.
- **The map is a globe:** a 3D planet you spin and zoom; it flattens out as you zoom in for detail.
- **Time controls:** real time, with fast-forward to the next event or milestone and a pause button.
- **Between interventions, you explore:** play detective, zooming into regions and spotting hints that something is going wrong before it gets bad.
- **Crises reward attention:** the sooner you catch a problem, the smaller its impact. Miss a hot spot under the ocean crust that an early decision left in place, and a volcano turns a calm stretch into an emergency you scramble to mitigate.
- **Readable warning signs, middle path:** clues like tremors start subtle, and your tools for reading them improve as you play.
- **Mastery becomes automation:** once you notice and mitigate something by hand (say, catching tremors early), the game rewards you with a tool that automates it, like an earthquake detector, so your attention moves on to a harder system.

### Living chronicles

Individual people's lived experiences, read region by region, are the game's hint system. They keep your finger on the pulse of a society and help when you feel stuck: the farms work, trade is stable, there are no wars, but nobody is inventing space flight.

- **Voices hint at the next nudge:** a farmer complaining that the river floods every spring, or a scholar who can't get rare metals, points to a change in the geography.
- **Fits the invisible god:** people wish and grumble to nobody in particular, and you happen to be listening.
- **Some voices mislead:** people don't always know what they need, and some want things that would harm them. These red herrings add difficulty.
- **Reading them is a skill:** one voice may be wrong, but many people across a region grumbling about the same thing likely marks the true bottleneck.

Sprint 7 built a first version for the early peoples: voices on the map close up and in a panel, grouped by place, with wrong ones explained once their trouble is over (see "Peoples that geography sets apart" above).

## A world with memory

**Direction agreed Dec 5, 2026:** a world that remembers is foundational to Societas's long-term appeal. The player should become attached to a civilization and want to watch its history unfold, feel like a god watching over an entire world, and take pride in creating a beautiful planet. The defining experience is emergent storytelling, supported by creation, stewardship and discovery.

History must be more than a timeline of text entries. It should accumulate in the world itself. A place should carry evidence of what happened there, and those traces should remain meaningful after the people who made them have changed or disappeared.

- **Consequences become memory.** An intervention can create an outcome the player did not intend. Rain that saves a harvest may be too intense and flood a valley. The flood becomes a remembered event; later generations avoid the low ground, move villages uphill, or build elevated homes. They learn through their own experience. The player does not directly teach them.
- **History changes places.** Settlements grow, move, transform, are abandoned, and may become ruins. Old roads, terraces, altered river courses, burned forests, eroded coasts and reclaimed buildings can make past events visible.
- **Memory is causal, not decorative.** A scar, ruin, custom or architectural adaptation should be traceable to an actual simulation event or accumulated condition. Do not scatter random ruins merely to make a map look old.
- **Civilizations are not immortal objectives.** Societies can rise, divide, migrate, merge, decline and disappear. Their influence can persist through descendants, shared practices, altered landscapes, routes, monuments, ruins and stories.
- **The world is worth looking at.** Prefer visual storytelling on the planet to explanatory paragraphs in dashboards. Text and data remain useful for explanation, but should point back to places and visible evidence.

### The first remembered place (sprint 8, a proposal for review)

One chain is built, end to end; everything else in this section is still direction.

- **What is remembered:** a flood that killed (20 or more dead of hunger) and that nobody answered. It becomes the story its people tell about that valley ("The year the river rose at …"), as in sprint 7, and it never fades while that people lives. A daughter people takes it with them.
- **What changes:** they no longer live on that flood ground. The villages the flood reached move their houses and granaries above the flood line, on the valley side, and keep farming the flood ground below. New villages of theirs pass the flood ground by for drier land, or build above the flood line from the start. Nobody tells them to; a people that never suffered the flood builds on it.
- **What the land keeps:** the old village site on the riverbank, its footings and a worn path up to the village above. It outlasts everyone who saw the flood and every notice about it. Clicked, it says what it knows (the year, the dead and the displaced, the moved river if there was one, the story), and the record opens at the chain from the site back to the flood and the river.
- **Why it matters later:** the next flood finds their granaries dry. The crop on the flood ground still drowns, so a great flood can still bring hunger, and their new villages pass by the richest land.
- **Open:** whether repeated small floods, damage without deaths or a flood the player answered should be remembered too; whether stories should fade, or be told differently by people who never saw the flood; whether a newcomer people should learn from the old site; what other events (drought, raids, a moved river's dry bed) should leave traces of their own.

### Visual variation and historical layers

The planet should feel detailed and varied without requiring an expensive unique model for every location or era. The intended direction is a reusable family of assets whose appearance is selected and combined from simulation state:

- **Biome identity:** vegetation, ground cover, rock, water edges and settlement forms appropriate to the local biome.
- **Environmental condition:** wet or dry, lush or sparse, seasonal, snowy, burned or recovering.
- **Age and history:** young settlement, mature settlement, abandoned place, ruin, and vegetation reclaiming old structures.
- **Cultural adaptation:** architecture, materials, farming patterns and infrastructure shaped by local resources, climate, history and the people who live there.

A settlement in an arid basin should not look like one in a wet tropical forest. A community with a remembered flood should eventually look different from one that never experienced it. Reuse base meshes, material and texture variants, seeded placement and overlays rather than requiring every combination to be a separate high-cost asset. Selection should be deterministic from location, seed and simulation state, so revisiting a place gives the same result unless its history has changed.

The level of detail should follow the camera: recognizable regional patterns at planetary scale, individual terrain and vegetation at regional scale, and settlement layout and architecture at close range. The performance budget remains a constraint; visual richness is not permission to make every object unique or expensive.

These are art and systems directions to prototype, not a completed asset specification.

### Three ways to look at the same world

A promising presentation model is three complementary lenses over one simulation, not three separate games. Their names and boundaries remain provisional:

- **Observer — experience the world.** A quiet, cinematic view with minimal overlays, environmental motion and lighting, a camera that makes it pleasant to follow places and events, and optional tours. The player can pause or change time speed.
- **Strategist — understand and intervene.** The fuller simulation interface: geography, climate, resources, populations, settlements, routes, warnings and intervention tools. It should help the player understand causes, trade-offs and likely consequences without implying direct control over people.
- **Historical — understand how the world became this way.** A timeline and historical inspection tools: revisit eras, compare before and after, follow migrations and routes, inspect the rise and decline of societies, and connect present-day landmarks, ruins and cultural adaptations to past events. Historical viewing should not mutate the live simulation.

These lenses are parked while the map-first Part 2 experience is tested. When revisited, they should change emphasis, camera, overlays and available inspection tools without hiding essential context arbitrarily. A player may select a settlement while observing and see a small identity card; the same place can open into deeper analysis in Strategist or its past in Historical. The existing cinematic-mode idea and living chronicles should be developed in relation to this model, not duplicated as unrelated systems.

## Look and zoom levels

The art direction is about 80% stylized and painterly, 20% data-forward. The painterly world is what you see while you lean back and watch; atlas-style data layers come up when you switch into detective mode.

- **Stylized base:** soft colors, like a living diorama. It ages well and suits a small team.
- **Data overlays:** clean, map-like layers for climate, tectonics, trade and the scoreboard metrics (population, prosperity of the poorest, happiness), in the spirit of Civilization and Cities: Skylines.
- **Three zoom levels:** planet, continent and city.
- **A fourth, block-by-block level is undecided:** it costs performance and assets. The living chronicles may already give the street-level human view through stories instead of tiny 3D people.

### A planet that feels alive

From the sprint 2 playtest, Dec 3, 2026. The planet felt static in play: no visible wind, no sun in the background, no movement. Everything here still comes from the simulation (see Art direction decisions).

- A visible sun, with the day-night line sweeping across the globe.
- Clouds and weather drifting along the real wind patterns, so trade winds and storm tracks can be seen.
- Ocean currents as slow, shimmering flows, with warm and cold water showing in the colour.
- Seasons you can watch, with snow and ice advancing and retreating.

### The simulation you can see

From the sprint 3 playtest, Dec 4, 2026. The game still felt static: a volcanic age left no evidence on the planet itself, no smoke, no ash, no change in the lighting mood, only the "dry data visualization layers". What the simulation does should show on the planet, not only in the data.

- Events you can see: ash plumes and smoke drifting on the real winds and a hazier sky during a volcanic age, comet streaks and craters, steam over hot seas.
- A sky that sets the mood: hazier and redder as the air thickens, white when the planet freezes.
- An ocean currents data layer.
- Toggles to hide the moon (it blocks the view when it passes in front of the planet), the sun (its light popping in and out is distracting) and the clouds (they block the terrain).
- Clouds that aren't only an equatorial band.
- A brush mode with different brush types, including smooth and roughen. Scroll zooms, shift-scroll changes the brush size, ctrl-scroll changes the brush strength. Left click raises terrain, right click lowers it, middle click moves the camera.

### The data panel: mini maps

From the sprint 2 playtest, Dec 3, 2026. In play it was hard to see all the data at once while shaping the planet.

- A column of small flat maps on the right side of the screen, each a rectangular projection of the whole planet showing one layer (distortion at the poles is fine). The globe stays the central view.
- Every layer gets one: temperature, rainfall, wind, ice, biomes and the rest; the first-life cradles layer is replaced by one map for each hardship (Dec 8, 2026).
- **Part 1 worldbuilding:** the right-hand planetary mini-map drawer belongs here. The player can show or hide maps or hide the drawer. **Part 2 societies:** leave this drawer out. Let boundaries, icons and motion show what is happening on the map, with short details available on hover, selection or keyboard focus.
- Suggested: click a mini map to put that layer on the globe; hovering anywhere drops a matching marker on every map.

### Art direction decisions

The initial art direction was set on Dec 3, 2026, before sprint 2. The distinction between scenery and gameplay signals below supersedes the earlier ban on decoration.

- **Scenery adds life; gameplay signals tell the truth.** Decorative texture, props and ambient motion do not need their own simulation entities. Anything that looks like a gameplay signal must reflect actual state: snow follows temperature, and boats moving along a trade route mean trade is happening. A boat rocking at a dock can be scenery. Make the two visually distinct. A decorative old wall is not an inspectable trace of an event.
- **The default view is "True colour":** the planet as an astronaut thousands of kilometres up would see it, with no data layer on top. The name comes from satellite imagery, where true colour means "as the human eye sees it", and the data overlays are its false-colour counterparts.
- **Green means life.** A lifeless planet is bare rock in muted browns, greys and beiges. Green never appears in True colour before life exists, so its arrival is the visual payoff of that milestone. Potential biomes stay a data overlay.
- **No visible hexes.** The simulation runs on hex cells, but every view samples them smoothly: soft coastlines, blended colour. A **developer mode** toggle strips the smoothing and artistic liberties and shows the raw cells for inspection and debugging.
- **UI: a consistent visual style, different by part.** Keep the controls timeless, neither futuristic nor antique, without requiring the same panels in every era. Part 1 supports worldbuilding; Part 2 leaves room to watch societies.

**Reference seeds,** to plant ideas, not rules to follow. The images are not kept in the repository, because none of them is ours.

- **A planetarium-style space app:** a dark instrument panel around a central globe, with data layers as small map previews beside it and a cutaway of the planet's interior. The model for the UI and for data views as companions to the globe.
- **A shaded-relief map of Alaska's Kenai Peninsula:** strongly exaggerated hillshade, warm bare rock and snow on the peaks, green only in the valleys, a pale flat sea with faint depth lines. The closest guide to True colour: relief drawn boldly, with life following water and shelter.
- **A painterly fantasy-continent map:** colour that drifts continuously with climate, from snow through cold browns to green and a desert ochre, with soft painted texture and branching rivers. Climate should read as gradients, not as bordered zones.
- **A top-down city-builder map export:** hypsometric land tints, meandering rivers, vegetation drawn as speckled density rather than flat fills. A guide for the continent-scale and data views.
- **An oblique view of a dense city-builder metropolis:** at a distance a city reads as a texture and a mass along its rivers, not as single buildings. A guide for the city zoom and for keeping its cost down.

## Science: facts first, then distort

> "Get your facts first, and then you can distort them as much as you please." Mark Twain

Dec 3, 2026. This is a guiding principle for the whole game. Every system starts from the real mechanism: what actually happens, why, and at what rate. Once that is known and modelled, the game may bend it as far as play needs, whether rates, ranges or outcomes.

- **Know the fact before bending it.** A distortion is a choice made against a known baseline, never a guess that stands in for one.
- **Write every distortion down,** with what the real value is and why the game departs from it. The star that never brightens (technical design 3.8) is the model.
- **Distort for play, not for convenience.** A bend should make the game more readable, more fun or more fair, not just make the code easier.
- **Keep it explainable.** A distorted rule must still give surprises that players can work out.

Examples from sprint 2:
- **Tidally locked worlds:** real tidal locking happens mostly around dim red dwarfs, not Sun-like stars, yet a locked world is a fascinating planet to play on. It is offered as a hard preset, and its climate may be bent so that its twilight band can hold life.
- **Carbonate-silicate thermostat:** it is modelled on its real mechanism. Its response time may be shortened if the real one is too slow to read in play.

## Simulation model: a rules-based climate model

The simulation is what makes or breaks Societas, and its value comes from detail. The planet runs on a rules-based climate model: believable and explainable, built on the rules of thumb geographers use, not real physics.

- **Why not real physics:** full fluid dynamics is enormously expensive and players couldn't read it. The goal is biomes that make sense, not exact weather.
- **Detail that matters:** elevation, latitude and poles, albedo, wind currents and ocean currents, since large-scale climate shapes society.
- **The butterfly effect:** without the warm Atlantic current reaching the British Isles, England would be far colder and the British Empire might never have existed. Players should discover effects like that.
- **Rules of thumb:** rain shadows behind mountains (the Andes leave one side dry and the other rainforest), wet and dry bands by latitude, warm and cold currents along coasts.
- **Layers that feed each other:** tectonics shapes the land, the land steers winds and ocean currents, those set the climate, the climate decides biomes, and biomes decide what life and farming can do. Change one layer and it ripples upward.
- **Each layer ticks at its own pace:** tectonics barely moves in human eras while weather updates constantly, matching how your powers shift as time slows.
- **Explainable surprises:** when something surprises the player, they can work out why.

**First playable slice (suggested):** a planet you can shape, with climate zones that respond as you change it, before life enters the picture.

## Tech stack (first pass)

Godot for the game and visuals, with the simulation core written in C++. Connie directs and Claude Code does the development.

- **Engine, Godot:** free and open source, and its scenes and scripts are plain text files that Claude Code can read and edit directly.
- **Simulation core, C++:** a billion-year planetary simulation is heavy maths, and Godot's own scripting language is slower for that. C++ is officially supported through Godot's extension system, which means better docs and fewer surprises on Godot updates. Rust was considered, but its Godot bindings are community-made.
- **Keep simulation and visuals separate:** the planet's maths runs on its own, fast and in the background, and Godot only draws what it produces.

## Setup, menus and updates

Windows first, with the easiest possible setup: download, run the executable, and the game starts.

- **Packaging:** Godot exports the game as one executable, with the C++ simulation shipped as a small library beside it.
- **Title screen first:** a classic main menu with New game, Load game and Options, then the barren rock.
- **Updates through GitHub Releases:** the game checks the repository's latest release now and then, and offers the download if a newer version is out. No Steam for now.
- **Code signing, later:** Windows SmartScreen warns people about unsigned executables, so a code-signing certificate may be worth getting before a wider release. Tabled for now: Connie is the only player and accepts the warning.

## Ending and future scope

**Direction agreed Dec 5, 2026:** the long-term experience should be sandbox-like, closer to a choose-your-own-adventure than a single prescribed race to a fixed ending. There is no required win condition that every player must pursue. The player may define an aspiration for a world, pursue several at once, change direction, or simply watch history unfold.

Multiplanetary development remains a possible major milestone and optional aspiration, not the mandatory definition of success or the only route to credits. Other possible aspirations include building a geographically diverse habitable world across several continents, seeing multiple civilizations coexist peacefully or otherwise, guiding a society toward technological milestones without directly controlling it, or watching isolated societies develop independently. These are examples of player-authored goals, not an exhaustive quest list.

The common measure across these playstyles should be the depth and diversity of the world's history (see **World legacy** above), not how quickly one civilization reaches a technological threshold. The player should be free to choose what kind of history they want to witness.

- **Societies keep advancing:** a modern society need not look like ours. Geography shapes its culture, values and manners, but the drive is always to keep advancing.
- **Base game stays on the home planet:** scope is fenced to one planet for now.
- **Future expansion, the whole solar system:** other planets and moons shape how easily a society advances (imagine humanity without the Moon or Mars). Shaping them extends the geography god's influence past the cradle, and a moon is geography on a bigger scale. Not to be forgotten, but parked until the base game is built.

### Owner decisions, Dec 7, 2026

Decided by Connie on Dec 7, 2026. Their implementation status is recorded in the technical design's decision log.

- **Past decisions don't hold the game back.** The project is ambitious and forward-looking. The old closed-canopy rule for the first tool users' homeland is dropped (built Dec 7), so the homeland follows the biome rule and has moved. Earlier choices are revisited when new mechanics and information call for it.
- **Slow speeds keep the world alive.** Speeds below a season exist so the player can explore the world without pausing it. The world keeps animating at them (weather, sun, land, routes and their traffic), so the player never has to stop the world to look around. The art direction leans on this: the world should feel animated and lively. Their units are the planet's own day by default, so a day a second is one of the planet's days; the existing Options row "Count Earth years, not the planet's" switches them to Earth-equivalent units. It is one control, not two. Built Dec 7: the units are the planet's own day (the one Options row switches them and the calendar to Earth's), and the player's weather fades in and out within seconds at every slow speed; at a second and a minute a second the sun and the land stay near-still, which is their true rate.
- **Town badges show trouble.** The badge sits over the affected place and shows the kind of trouble and whether hunger has begun. The clock and camera stay with the player. Hover or activate the badge to read the forecast and its cause. [A Believable Landscape](sprints/a-believable-landscape.md) records the change.
- **Part 1 is rethought around how hard the society's life will be (Dec 8, 2026). The stage survey and Time are built in [The World's Hardships](sprints/the-worlds-hardships.md). The start picker is built in [Where the Story Begins](sprints/where-the-story-begins.md); the hardship-driven film is built in [The Hard World's Film](sprints/the-hard-worlds-film.md).** Part 1 assumes that intelligent life will arise on the planet. The world is always habitable; what the player shapes is how easily, how soon, and in what ways it will be hard for the people who arise. The question the opening answers changes from "will life start?" to "in what ways will life be difficult here?".
  - **Measure hardship, not odds of life.** The first-life cradles view and the habitability odds readout are removed from the opening; they do not stay as scaffolding. The world's hardships for a people are measured instead: scarce fertile land, harsh or swinging climate, isolation, poor soil, scarce salt or metal, floods, droughts, volcanic and seismic risk, and how few places make a good first home. Each reading names its cause on the planet, as the odds readout does now. The player's edits to the planet (shaping land and water, orbit, spin, star, moon) are how they answer "in what ways will it be difficult?".
  - **How long intelligence takes is part of the difficulty.** A harsh world takes longer to produce the first tool users than a kind one. It is a reading the player sees and the film's length and content reflect, derived from the same hardships.
  - **The eon film tells that difficulty.** A world that will be kind to its people gets a film much like Earth's story. A hard world gets a different film that spends its time on the features that will make the game hard: the long ice age, the thin and dry interior, the strait or desert that will keep peoples apart, the volcanic belt. The film's content follows the measured hardships; its camera, timing and wording stay authored (see "The eon movie"). Built Dec 9, 2026: [The Hard World's Film](sprints/the-hard-worlds-film.md).
  - **Presets stay as difficulty.** The presets-as-difficulty idea (see "Steering") is kept, and its meaning moves from "can life start" to "how hard will the first society's life be". The player knows what they are asking for before the commit.
  - **The player chooses where the first peoples begin.** At the commit, with complete freedom, the player picks the first peoples' starting place anywhere on land: a desert, a polar region, a forest, a coast, a mountain valley. Only the ocean is excluded. The choice has a large effect on the early game, because the people begin with the food, water, warmth, shelter, salt and neighbours of that place, and their first practices, beliefs and routes grow from it. A desert start and a river-valley start are different games; a polar start is a very hard one. The readout shows, before the commit, how hard the chosen place is and why. Built Dec 9, 2026 ([Where the Story Begins](sprints/where-the-story-begins.md)). This replaces the rule that the simulation picks the homeland from the biome rule (see the technical design's decision log, "where the first tool users appear").
  - **A deliberate exception to the pillar (accepted by the owner, Dec 8, 2026).** Choosing the start places the first people, which the geography pillar otherwise forbids. It is allowed once, at the commit, as part of building the stage: the player chooses where the story begins, never what the people do, and never again after the commit. The film says why the people arose there ("you chose the high desert; here is what it asks of them"). Record it as a distortion with its reason when it is built.
  - **A floor for food and water (accepted, Dec 8, 2026).** A start must pass a baseline so the people do not die off at the opening. Proposed test: the place has fresh water within a short walk (a river, a lake or a spring), and its wild food, in a bad year of its own climate (about one in twenty, from the weather's local swing), still feeds the opening band for the year. The map greys out places that fail and says which part failed and by how much; it offers the nearest place that passes. Freedom stays complete in the sense that matters: a polar coast with fish and sea mammals can pass, an inland ice cap cannot, and the player can edit the planet in Part 1 until their chosen place does. The test lives in the sim, uses the same food and water models Part 2 uses, and its thresholds are set when it is built.
  - **The opening’s known land is centred on the homeland.** The 1,500 km reach is measured from the player's chosen start, as it is now from the homeland (technical design, "the opening's reach"), so every trouble the people meet is one the player's weather can still answer.
  - **Higher risk, higher reward (accepted, Dec 8, 2026; the four kinds of reward below are agreed).** A harder start earns more. Mana from milestones is scaled by the start's difficulty, from the base amount at the easiest start up to about double at the hardest (proposed; the curve is tuned in play). Only milestones reached count, so choosing a hard start earns nothing by itself and cannot be used to farm mana: the first harvest, the first village and the rest must still happen. Other rewards to consider: a larger opening store of mana to meet the first crisis; earlier instruments (see [engagement ideas](sprints/engagement-and-retention-ideas.md), idea 3), because a hard start gives more trouble to read; a mark on the world's record and legacy card naming the hard start and how it went; and a founding story told by the first people about the place they chose, only when they come through a lean first generation.
  - **The Part 1 scoreboard is rethought (accepted, Dec 8, 2026).** Its dials (population as the share of the planet that can support life, prosperity of the poorest as how livable the harshest regions are, happiness as climate stability) were written for the habitability puzzle (see "Scoring, rewards and consequences"). They are replaced by three dials that show the player how their edits move the difficulty: **Ease** (how kindly the world treats a first people overall), **Time** (how long the first tool users take to appear) and **Steadiness** (how steady the climate and the land will be over the people's first millennia: floods, droughts, swings, volcanic and seismic risk). The chosen start's own difficulty is shown beside them, not folded in. Part 2's dials, which measure this people, are unchanged. Names and exact meanings are tuned against contrasting worlds and presets.
  - **Time to first intelligence is a capped quadratic (decided).** Let `D` be the world's overall difficulty from 0 (the kindest allowed world) to 1 (the hardest), then `time = T_min + (T_max − T_min) × D²`. The square keeps kind and middling worlds close to Earth's span and makes the hardest worlds noticeably slower. `T_max` is a hard cap, so no world makes the player wait without limit; the eon film also keeps its skip button. `T_min` and `T_max` are set from Earth's own history as the reference when it is built, and written down with the other distortions.
  - **How the hardships combine into readouts the player can act on (accepted structure, Dec 8, 2026).** The aim is a reading that explains itself and that the player can move with an edit.
    1. **Score each hardship on its own, with a cause.** Each of the nine hardships gets a 0 to 1 score from real simulation quantities (for example food per person in a bad year, the share of land with a swinging climate, river flood risk, distance to salt) and a named place or feature behind it. Click a hardship to see its place on the globe and a one-line reason.
    2. **Sort them into two families.** *Means* (fertile land, poor soil, salt and metal, few good first homes, isolation) feed **Ease**. *Swings* (harsh or swinging climate, floods, droughts, volcanic and seismic risk) feed **Steadiness**. A family reads the worse hardship more heavily than a plain average would, such as a weighted power mean, so one severe flaw is not hidden by many mild virtues.
    3. **Measure the stage and the start separately.** The planet-wide dials score the land the first people could ever reach, weighting the best places most, since the player picks the start. The start's own difficulty scores the area within 1,500 km of the chosen place. Moving the start changes only the second.
    4. **Overall difficulty `D`.** `D` combines Ease and Steadiness with the same worst-weighted rule, and Time follows from `D` by the curve above. A hard world is hard because of identifiable causes, not an opaque number.
    5. **Show the ripple.** After each edit, show which hardships moved and by how much, with the previous value kept as a ghost marker, and a short note naming the edit's effect ("the new strait cut isolation up, flood risk down"). This continues the design notes' "show the ripple" decision and replaces the live-odds flash.
    6. **Presets calibrate it.** Each preset's overall difficulty sits as a tick on the dials, so the player sees where their world falls between "Earth-like" and the hardest preset.
    7. **Per-hardship maps replace the cradles view.** In place of the first-life layer, each hardship has its own small map (see "The data panel: mini maps"); the player can show the one they are working on.
    8. **Show two families, with a detail view (decided).** The main readout shows only the two families, Ease and Steadiness, with Time and the start's difficulty beside them. A detail view opens the nine hardships, their causes and their maps. The player does not face nine rows by default.
  - **Tuning is delegated.** The exact scores, weights and thresholds for the nine hardships and the food and water floor, `T_min` and `T_max`, and the reward curve for hard starts are set and tuned during the build against contrasting worlds and presets, and recorded in the technical design's decision log with their reasons.
  - **Open:** whether the player needs a second currency (see below).
  - **A second currency is parked, not decided.** Mana is the only currency. Revisit a second currency only if play reveals a need. Local instruments improve through use and do not need a currency.
- **Options keeps its new rows.** Graphics and Earth years stay. Options will become a full settings page as the game's menus grow.

### Owner decisions, Dec 9, 2026 (Restless Ground)

Decided by Connie on Dec 9, 2026, and built the same day in [Restless Ground](sprints/restless-ground.md).

- **Tectonics and volcanism are a Part 1 layer the player edits, and their effects carry into Part 2.** The design of the mechanic was delegated.
- **Plates as a map.** The planet has a plate map seeded from its terrain, with boundary kinds (ridges, rifts, subduction arcs, collision belts, transforms) and hotspots. The player edits plates and boundaries. There is no live continental drift.
- **Tectonics may rework terrain.** Plate edits and boundaries can reshape what the player sculpted while Part 1's time runs.
- **All four Part 2 effects:** lasting ground (volcanic soils, the hardship reading from real boundaries), local volcanic winters from actual volcanoes, eruptions and earthquakes that hit peoples (built now, ahead of a disasters sprint), and a paid, local Part 2 power over the ground.
- These follow earlier rules: disasters are rare, conservative, warned of and spaced; Part 2 shows the consequences of Part 1 through play and never names the player's edits.

## Open questions

- [x] What does the player do during the slow early eons so the opening hooks them?
- [ ] What makes a society change over time: what is a people made of in the simulation? Sprint 6 proposes the part this loop needs (groups on the land, food from the world, four rules; see "The first society loop" above), for review; culture, ideology and technology stay open.
- [ ] Which systems get detectors to unlock, and in what order (earthquakes, climate, disease)?
- [ ] How do rewards and consequences get triggered, and how are they balanced?
- [ ] Is there ever more than one dominant species competing on the same planet?
- [x] How do the scoreboard metrics apply before a society exists?
- [ ] How subtle should the earliest warning signs be before any tools are unlocked? Sprint 6 shows signs on the land first (ground and fields changing colour, rivers low or high, settlements changing colour), then a warning on the interface; whether that is subtle enough, or too subtle, needs players.
- [ ] Does "acts instead of sliders" cover every slider, including the orbit nudge? The moon-forming impact can replace the spin and tilt sliders; the orbit nudge was asked about on Dec 3 and not settled.
- [x] Which planetary settings lock in when first life appears, and which stay open in later chapters? Answered Dec 4, 2026: they lock at the player's commit to Part 2, not at first life, and all planet-defining settings lock (see "Two parts").
- [ ] How does mana flow beyond the first harvest: which pieces of a society's history earn it, and how much? Sprint 6 proposes a handful of moments (above, and the decision log), for review.
- [ ] Does the eon film need more milestones (complex life, a mass extinction, an ice age) once the simulation can show their causes?
- [ ] How does the species discover new land, and what does discovery unlock beyond close-up detail? Sprint 6: the known land grows as groups settle farther out, and the close-up terrain follows; nothing else is unlocked yet.
- [ ] What should a people's identity be made of beyond its land and its stories? Knowledge Travels proposes a first model, for review: practices a village uses (learned from need or heard along trade routes, taken up only where they fit), beliefs grown from what befell a people, speech that parts with time apart and borrows words through trade, and how a people decides (bands, elders, chiefs). See [docs/sprints/knowledge-travels.md](sprints/reports/knowledge-travels.md). Which practices come next, and how far the model should reach before it needs a catalog of techniques, are open.
- [ ] How often should the chronicles mislead, and should a misleading voice ever be explained before its trouble is over? Sprint 7: about one in ten voices, explained once the trouble ends.
- [ ] What historical events and accumulated conditions should leave persistent visual traces on the planet, and how should those traces affect later generations? Sprint 8 builds one: a remembered flood moves villages above the flood line and leaves the old village site (see "The first remembered place").
- [ ] What is the smallest useful set of historical asset states and biome/cultural variants that can create visible change without exceeding the performance budget?
- [ ] Should Observer, Strategist and Historical become explicit modes, and which tools and views belong to each?
- [ ] Which dimensions make a world's legacy feel meaningful, and how can they be measured without rewarding event spam, raw counts or collapse for its own sake?
- [ ] How should player-defined aspirations be represented without turning the sandbox into a fixed quest checklist?

First life (model and numbers in [technical design](technical-design.md)):

- [ ] The timescale: an Earth-like planet reaches first life in about 100 million years at pace 1 (about 88 million on the default planet), about 90 seconds at the top speed. That is 3 to 7 times faster than Earth, logged as a deliberate distortion in the decision log. Is that the right pace, or should it be faster or slower?
- [ ] Chance: the chemistry has no luck, so tuning reads as a pace, not a dice roll. That is also logged as a deliberate distortion. Should a little luck return, for example a threshold drawn from the seed, so two identical planets can differ?
- [x] The lever: sculpting is a weak lever on Earth-like planets. One island barely moves the odds there, because the odds count total low coast. Scoring only the best 16 or 32 cradle regions saturated on every planet, even water worlds, so it was dropped. Sculpting matters most on water worlds, dry worlds and cold planets, and the panel shows each edit's effect in kilometres of coast. Keep this measure, or let deliberate archipelagos count for more, at a cost to realism? Answered Dec 3, 2026: local wins count, so one perfect warm bay matters as much as miles of average coast (see "Shaping the young planet").
- [ ] Vents: should a frozen planet be able to start life, slowly, at its deep-sea vents?
- [ ] After first life: should the cells spread, show in the oceans' colour, or die out if the planet freezes? Life cannot die out yet.
- [ ] The green ring: the moment of first life is marked by a green ring. The art direction says green means life and never appears in True colour before life exists. Is a green marker acceptable, or should the marker use another colour?
