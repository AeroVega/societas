# The age of life

Between the world the player made and its first people lies a journey through that world's natural history. It is one continuous film, flown over the planet itself, that dwells on the ages that changed it. This document says how it works. How it was tested, and films of it, are in the sprint reports: [the first](sprints/age-of-life.md), and [the second pass](sprints/age-of-life-second-pass.md), which made the close views scenes of their own.

## The chapters

A world has six or seven chapters. The simulation works them out from the planet's own climate, land and life (`sim/core/include/societas/sim/ages.h`), and says where and when each happened and why.

| Chapter | Where it is seen | What decides it |
| --- | --- | --- |
| The world we made | Up to three sights: the last marks its story left (craters, volcanoes, straits), its greatest river from the sea, its boldest mountains | The planet as it stands at the commit |
| First life | The best cradle on the planet | A warm shallow shore on an open sea, or the vents of the deep where shores are poor |
| Oxygen fills the air | The widest warm, sunlit shallows, then the edge of the planet | How much of the sea is sunlit shelf sets how long oxygen takes |
| Life comes ashore | The coast where life lands | Climate, coasts and where the life in the sea is |
| A world takes root | The finest unbroken stretch of the world's best habitat, among hills and by water | Soil, rain and warmth. The land greens outward from where life came ashore |
| A hard age | Where it took the most, then where life held on | Only where the planet's own climate brings one: see below |
| The first people | Their homeland | The start the player chose, or the best ground |

**A hard age is not an event every world gets.** Each world's climate is run under three pressures, and the chapter tells the one that does the most harm: an ice age (roots break rock, which draws carbon dioxide from the air), a drought (the same cooling where there is little land for ice), or a wandering tilt (a planet with no large moon to steady it). It must take at least a tenth of the land's plant growth, or lay ice on at least 7% more of the land, or take 8% of its rain. A world that none of them would hurt has no such chapter.

## The close views

Five of the chapters come all the way down: first life, oxygen, life ashore, a hard age and the first people. There the film is cut, as a documentary's is. Something that belongs to the place (the line of the sea, a wave, blown snow or dust, a tree close by, smoke) sweeps across the picture, and behind it stands a scene of its own, with its own camera, light and sky, measured in metres. The picture is solid from edge to edge. While it covers the screen the planet behind it is not drawn. Another sweep leads back to the planet, where it was left. **A world takes root has no close view**: the flight through the growing forest is the chapter.

Which scene is played follows from what the world is like at that place, as it stands at that chapter with everything the player has done to it. The first line whose conditions hold is played.

| Chapter | Where | What is seen |
| --- | --- | --- |
| First life | A deep-sea cradle | Vents in the dark, what clings to them, the pores of the rock where it began |
| | A burning volcano within 330 km | Hot springs in sunlit shallows under the mountain |
| | A strong tilt (40° or more), or a wet coast (1,500 mm or more) | Tall columns in deeper water, built to stay clear of a changing sea and of what the rivers bring down; the mat that builds them; single cells dividing |
| | A warm sea (24 °C or warmer) | A reef close under the waves, its mat, its cells |
| | Otherwise | Single mounds on open sand, their mat, their cells |
| Oxygen | A volcano within 330 km, burning or cold | Dark flats with mats of rust and red. They steam where it still burns |
| | Mostly sea (80% or more round about) | Open shallows with pale banks of sand |
| | Otherwise | Tidal flats along a coast, on some with living domes that stand out of the water |
| Life ashore | 12 °C or colder | A shingle beach |
| | A volcano within 160 km, burning or cold | Black sand |
| | Very wet (2,300 mm or more), with a river near | A river's mouth with banks of mud |
| | A steep coast, or a cool one (19 °C or colder) | Rocks and pools |
| | Otherwise | A sandy beach |
| A hard age | An ice age | A snowstorm and the beasts that walk through it, the front of the ice, the valley it did not reach |
| | A drought, in a cold or a warm land | A lake that shrinks, the crossing of its bed, the last water |
| | A wandering tilt | One place through a year of extremes, the herds that follow the light, the grove where they can stay |
| The first people | By the sea (within 15 km) | Tide pools and shellfish on a rocky coast |
| | Desert, or a dry upland (950 mm or less at 600 m or higher) | The mouth of a cave with hands painted on its wall |
| | Open land | A lookout over the herds on the grass |
| | Cold land (6.5 °C or colder; up to 9.5 °C below 1,100 m) | A fire among rocks and snow |
| | 1,100 m or higher | A stony brow over the morning's cloud |
| | Forests of the warm belt | Digging for roots under great trees, by a river |
| | Otherwise | The bank of a stream in the woods |

Within a scene, its light, sky, water, ground, plants and far horizon are worked out from the same readings, and the planet's seed and the place decide the rest (`LifeScene._one_of`). The sand of a shore is near white on a world with little land, golden on one like Earth, and red on a dry one (`LifeCasting.sand`). The seed decides the side every scene is filmed from, the hour of the day in most of them, and autumn in a cool wood. Two worlds with the same kind of scene therefore still look different, and the same history always looks the same. A chapter seen again shows the world it happened in, whatever has been done to the land since. After a load those readings are taken anew.

The creatures are an artist's picture of a chapter that did happen, at the place it happened. They are not a census. The simulation keeps no species from this time except the wild lineages the first people can later tame. Life ashore begins in the sea, some 95 million years earlier, with colonies, sea-floor animals and large swimmers. That is how every world gets from single cells to a walking animal, and the simulation dates only the landing.

## One film

The journey runs from the world as it was made to the first people without asking for anything. At the end of each chapter from the first life on, the picture is held while the chapter's explanation is read; then the words step aside, the land is looked at for five seconds (`LifeJourney.LOOK_S`), and the film goes on. A new chapter reached is still kept as the autosave.

The words are a chapter's age, name and place, which come when the camera has arrived, and one line under them in a fixed place. While the camera flies, the line says what is being looked at, in the close views too. At the chapter's end it says why the age was what it was. A line is left up for as long as it takes to read (1.2 s and a third of a second a word, at least 3 s), in real seconds, so three times the speed does not hurry it: a line that comes due while another is still being read waits, and only the latest waits. A pause holds everything.

Until December 2026 each chapter stopped and offered the worldbuilding tools. The player now shapes the planet before the age of life only. The simulation still holds the rules for shaping an age (`ages::tool_rule`, `RestoreAge`), so a world saved with changes in it plays on with them; if such a change leaves no way on, the age is put back as it was and the film says so.

**What nature leaves open.** Before the first camps are named, up to three questions can come up: a herd that could cross in a glaciation, how far the nearest herd ranges, and one more wild lineage that could live on near the camps. Each is asked once, and left alone, nature decides.

## Getting through it

| | |
| --- | --- |
| `Space` | Pauses, and goes on |
| `+` and `−` | Three times as fast, and back |
| `Esc` | Skips to the first people. While paused, opens the menu (also the **Menu** button) |
| **Next chapter** | Jumps to where the next chapter comes to rest; from there, goes on |
| **Skip to first people** | Lives through every chapter that is left without a stop |
| A click on the thread of chapters, while a chapter is held | Flies a completed chapter again. It asks the simulation for nothing |
| **See the ages again** | The same, from the page where the people are named |

The keys are the ones bound to pause, faster, slower and cancel in **Options > Controls**. With **Reduce motion** the flights are replaced by short fades from chapter to chapter, and the close views hold still. A close view that is over before its chapter comes to rest (oxygen, the first people) is shown first, for at least seven seconds.

A new chapter reached is kept as the autosave. A save made during the film opens at the last chapter reached and goes on from there. **Before the age of life** is kept as before.

Skipped, sped up, watched, paused, saved or loaded: a journey nobody edits ends in the same world, byte for byte (`sim/tests/sim/ages_test.cpp`).

## How it is built

**The simulation holds the ages.** Between the commit and the first people the world is in `Era::Ages`. Its clock stands at the last completed chapter and moves only by `CommandType::AdvanceAge`, which names the chapter it leaves, so asking twice moves it once. Every chapter's world is worked out from one base: the planet at the commit, or at the end of the last chapter the player shaped. Nothing that was only shown on the way can change the result. `RestoreAge` brings back a checkpoint of the whole world from the moment before the first change. After an edit, `look_ahead` lives the rest of the journey on a copy in the background, which is where the band's words come from.

**The game directs it.** `game/scripts/life/`:

| File | What it does |
| --- | --- |
| `life_journey.gd` | The director: which chapter, which of its modes (waiting, circling, coming down, at rest, asking), the player's requests. It reads `state.journey` and `state.eon.chapters` and never runs ahead of them |
| `life_passages.gd` | Where the camera goes at each kind of chapter, how fast the years pass on the way, and the light |
| `life_flight.gd` | A flight as a smooth course over the drawn land, laid out before it is flown: speed, heading (one smooth curve; the forest keeps its own, `keep_from`), lean, and clearance of the ground ahead |
| `life_stage.gd` | Shows the close views: prepares the next one beside the game, sweeps it in and out, and says when the planet need not be drawn |
| `life_setting.gd` | Reads what the world is like at a place: climate, coast, rivers, volcanoes, the shape of the land to the horizon. Plain data |
| `life_casting.gd` | Chooses a scene and its make-up from those readings (`PLAYS`), and works out the place's sun, air and sea |
| `life_scene.gd` | What every scene is built with: shots with their own set, light and camera, and the ground, water, plants, animals and rocks |
| `life_scenes/` | The scenes. `life_makers.gd` holds the seven camps of the first people, `life_landfall.gd` the way from the sea to the shore |
| `life_grazer.gd`, `life_people.gd` | The grazers and the first people: skeletons posed every frame (`life_bones.gd`), with no animation files. A grazer's feet stay where they are set down |
| `life_hud.gd` | The words and how long they stay, the thread of chapters, the last choices |

*Fast camera, fast time; slow camera, intimate time.* Round the planet hundreds of millions of years go by, low over the land a few, and at the place itself none.

**The land greens in the shaders.** Each cell knows when life reached it. The globe, the terrain and every tree compare that with the age shown, so the forest that grows under the flight is the one that will stand there afterwards. While the camera comes down, the terrain and trees along the next five seconds of the flight are built ahead of it (`RegionView.ahead`).

**The first time on a machine** the graphics driver has nothing ready, and the first way down to the land used to stop for up to three seconds, several times. The title compiles the shaders of the ages with the rest (`Backstage.SHADERS`: a new shader belongs in that list). The pipelines are built on worker threads for whatever stands in the scene, seen or not, so a tile of the land stands there from the start (`RegionView._stand_in`), the title draws the land and the waterfalls once out of sight, in the sun (`Backstage.SUNLIT`), and a close view stands a second before it is first drawn. A close view itself is built on a worker thread from plain data while the flight is still on its way. This only works for the multisampling level in the project's settings, which `GraphicsQuality.apply` therefore sets with the viewport's. To see what a new machine sees, give every shader a no-op it has never had and play `{"backstage": true}` before the journey with `{"times": ...}` round it: the fourth number in the `pipelines` column counts those that were not ready when they were drawn, and should stand still.

**To change a close view**, look at it by itself. `tests/life_lab.tscn` plays any scene in any setting a few seconds after it was changed, and prints what it costs to build and draw. Its first lines say how. A new variant is a line in `PLAYS` and a function in the scene; the flow test builds every play there is.

**The models** (`game/assets/art/life/`) are made by `game/assets/art/src/early_life.py`: mounds and cells and the first plants there, the animals of the sea and the two that leave it in `early_sea.py`, the grazers in `early_animals.py` and the shaggy beasts of the cold in `early_beasts.py`. A grazer is one solid shaped from its bones and muscles. The five people (`early_people.py`: maker, learner, watcher, gatherer, pointer) start from two of the [Human Base Meshes](https://www.blender.org/download/demo-files/) by Blender Studio (Dan Ulrich, CC0), kept in `people_base.blend`. Each is shaped, posed and painted there, and wears hides that Blender's cloth simulation let fall on the posed body. The maker's pose in the file is the moment stone meets stone.

![First life and oxygen side by side, and the four hard ages](sprints/age-of-life-second-pass/ages-apart.jpg)

![Seven camps of the first people](sprints/age-of-life-second-pass/first-people.jpg)

```powershell
blender --background --factory-startup --python game/assets/art/src/early_life.py -- microbes swimmers grazers   # these; all of them without a name
```

## Sound

Ten pieces, made the way [the opening's score](opening.md#the-score) is and with its three notes: D, A, D, the call of the fire. They come whole over the bare world, small in the sea, broad over the forest and in the minor through the hard age. At the camp they are played on gut alone, by the fire they belong to.

| Piece | Where | What it is written to |
| --- | --- | --- |
| `life_race`, `life_rise` | Round the planet. The flights gain voices as life does | Nothing: they can stop wherever the next place comes into view |
| `life_world` | The world we made | No place: the sights take as long as their flights do |
| `life_sea` | First life | Half the orchestra stays above the surface. The name at 8.6 s |
| `life_air` | Oxygen fills the air | The rise from the sea at 25.4 s, the day round the planet's edge and the name at 32.5 s |
| `life_deep` | Life ashore, while it is still in the sea | Through the surface at 5.6 s. It hands over at 17.6 s |
| `life_shore` | Life ashore, from there | The name at 10 s, the first steps at 14.6 s |
| `life_roots` | A world takes root | The drop to the trees at 10.4 s, the great chord at 25 s |
| `life_hard` | A hard age | The leap at 7.3 s, the name at 14.6 s |
| `life_home` | The first people | The camp at 12.6 s, somebody learns the call at 25.2 s, their land opens from 34.7 s and is whole at 40.95 s |

The times count from the start of a chapter's low flight and match `life_passages.gd`; `life_shore` begins at that file's cue "ashore". If those change, change `the_ages` in `tools/score.py` and `CHAPTERS` in `soundscape.gd` with them. `soundscape.gd` lines a piece up by its great chord, so a skip or a chapter opened at rest starts it there.

The world has its own sounds: wind that grows as the camera comes down, surf on the coasts, the sea from under it, the plunge through the surface and one stone struck on another. In a close view, which is out of the planet's reach, each shot says how much of these is heard, and a soft rush goes with each sweep.

```powershell
cd tools
py -3.12 score.py ages
py -3.12 -c "import compose; compose.ages()"
```

## Saves

The ages came with save version 54, and versions 51 to 53 still load. A world saved before the commit opens in worldbuilding and has the whole journey before it. A world whose people are already there stays as it was: its past is told from the five milestones it was saved with, and those can be looked at again.

## Checking it

- `sim/tests/sim/ages_test.cpp`: the chapters of many kinds of world, watched against skipped, edits, undo and restore, saves at every point, refusals, tools
- `game/tests/flow_test.gd`: the journey played through the interface, with a pause, the film going on by itself, a save and a load, a look back, reduced motion, the way straight on, and every flight's height over the land; each cut to a close view and back, a skip, a load and a new window size in the middle of one, and every scene built in every make-up
- `game/tests/audio_test.gd`: the pieces and sounds
- `planet_tour.gd` plays it by script. This films the whole of it from a save:

```json
[{"load": "world.societas"}, {"pause": true}, {"settle": true}, {"life": "begin"},
 {"life": "rest", "chapter": 1}, {"shot": "first_life"},
 {"life": "people", "shots": true}]
```
