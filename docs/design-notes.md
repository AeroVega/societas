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

1. **Barren rock:** sandbox shaping of oceans, sun distance and planetary makeup, with odds of life forming.
2. **First life:** get life to appear at all.
3. **Multicellular life:** tune the climate so evolution can proceed.
4. **Early intelligence:** keep the climate stable enough for a thinking species to emerge.
5. **Society and onward:** civilizations rise, and the planet's geography shapes who leads.

**One continuous game.** Fast-forward carries you between milestones, rushing time until something interesting happens (first cells, a mass extinction). Later starting points unlock as you play, but they are drop-in points on the same timeline, like chapter select in a story game, not separate mini games.

**Keep the opening a hook, not a chore.** The early eons must not become a two-hour grind every new game. Ideas so far: treat them as a tuning puzzle with live odds, fast-forward to milestones, and let veterans start at later chapters.

## Steering: nudge toward a living planet

Dec 3, 2026, after the first playtest. In the opening chapters, always ask how the game can nudge the player toward a planet that can host life as we know it. A planet on which a society can never develop is a dead end, not an interesting choice.

- **Much tighter limits on the orbit and planet controls.** The engine's ranges (any zone from Mercury to Saturn, eccentricity up to 1/3, tilt up to 180°, days from 6 hours to tidally locked, radius from Mars to 2.5 Earths) let the player stray far from a livable world. The player-facing ranges should sit well inside them, around values that support life.
- **Presets choose the difficulty.** Instead of free sliders, the player picks from preset planet sizes, spins and orbital characteristics. An Earth-like preset is the easy path; harsher presets, such as a small or large planet, a long or very short day, a high tilt or an eccentric orbit, are how a player asks for a harder game.
- **Earth-like defaults.** The default planet starts Earth-like: Earth's sunlight and year, Earth's tilt and day, and Earth's share of carbon dioxide in the air.
- **Nudge, don't block.** Within the allowed range, the game should keep showing the player whether the planet is heading toward or away from habitability, for example through the live odds of life planned for the opening chapters.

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

## Scoring, rewards and consequences

There is one shared scoreboard, and what it rewards is a society that does well for everyone, not just the biggest empire.

- **Population:** how many people the planet supports.
- **Prosperity of the poorest:** how wealthy the society's poorest people are.
- **Happiness:** how content the people are.

**Rewards are rare and earned.** Hitting milestones on the scoreboard unlocks direct interventions that bend the geography pillar, like dropping a genius mind into a society to push it one way or another. They feel special because you can't spam them.

**Consequences push back.** Mistakes in your geography come due: a volcano you neglected finally erupts, or bad luck strikes. With rewards come consequences, depending on how the story unfolds.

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

## Look and zoom levels

The art direction is about 80% stylized and painterly, 20% data-forward. The painterly world is what you see while you lean back and watch; atlas-style data layers come up when you switch into detective mode.

- **Stylized base:** soft colors, like a living diorama. It ages well and suits a small team.
- **Data overlays:** clean, map-like layers for climate, tectonics, trade and the scoreboard metrics (population, prosperity of the poorest, happiness), in the spirit of Civilization and Cities: Skylines.
- **Three zoom levels:** planet, continent and city.
- **A fourth, block-by-block level is undecided:** it costs performance and assets. The living chronicles may already give the street-level human view through stories instead of tiny 3D people.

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

The base game rolls credits when your species leaves the cradle and becomes multiplanetary, and you can keep playing in sandbox mode afterwards.

- **Societies keep advancing:** a modern society need not look like ours. Geography shapes its culture, values and manners, but the drive is always to keep advancing.
- **Base game stays on the home planet:** scope is fenced to one planet for now.
- **Future expansion, the whole solar system:** other planets and moons shape how easily a society advances (imagine humanity without the Moon or Mars). Shaping them extends the geography god's influence past the cradle, and a moon is geography on a bigger scale. Not to be forgotten, but parked until the base game is built.

## Open questions

- [ ] What does the player do during the slow early eons so the opening hooks them?
- [ ] What makes a society change over time: what is a people made of in the simulation?
- [ ] Which systems get detectors to unlock, and in what order (earthquakes, climate, disease)?
- [ ] How do rewards and consequences get triggered, and how are they balanced?
- [ ] Is there ever more than one dominant species competing on the same planet?
- [ ] How do the scoreboard metrics apply before a society exists?
- [ ] How subtle should the earliest warning signs be before any tools are unlocked?
