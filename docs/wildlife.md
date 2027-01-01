# Wildlife: a planet with animals of its own

The planet's ordinary animals are part of the simulation. They are there before people, they do not wait to be watched, and what people do to them has consequences for both. This page says how it works, what each part may rely on, and how to change it. The sprint that built it is reported in [living ecology](sprints/living-ecology.md).

## The parts

| Part | Path | What it holds |
| --- | --- | --- |
| Numbers | `sim/core/*/sim/wildlife.h`, `wildlife.cpp` | How many of each species live in each district, and how that changes in a year |
| Species | `sim/core/src/sim/wildlife_species.cpp` | The table of 42 species: size, food, climate, country, growth, dealings with people |
| People and animals | `sim/core/src/sim/wildlife_people.cpp` | Hunting, clearing, pests, names, domestic lines, stories |
| Animals near the camera | `sim/bindings/sim_wildlife.cpp` | Which herds stand where, how they walk, feed, flee, fly and swim, and what the renderer draws |
| View | `game/scripts/wildlife/`, `game/assets/shaders/wildlife/animal.gdshader` | Loading models, one multimesh for each model and level of detail |
| Pages | `game/scripts/ui/shell/animal_page.gd`, and sections of the place, people, land and world pages | What the player can read, and "Go and see them" |
| Models | `game/assets/art/src/wildlife.py`, `wildlife_heads.py`, `wildlife_sculpt.py`, `game/assets/art/wildlife/*.res` | The Blender source (the species, the heads of the four-legged ones, and the tools they are sculpted with) and the 51 built models, 42 wild and 9 kept, with their baked movement |

**One rule holds it together: the numbers decide, and the view only shows them.** `step_wildlife` reads the published snapshot and never writes to it. Nothing about the camera, the zoom or the frame rate can change a population.

## The numbers

The planet is divided into the districts of a level-6 grid, about 110 km across on an Earth-sized planet. `Table` holds, for each species in each district, how many animals the land or water there could carry. It is worked out from the world (temperature, rain, biome, slope, rivers, lakes, coast) and never saved. It is built again when the world changes, and the animals stay where they were: an ice age does not move a herd, it starves it.

Once a year `step` does this in each district:

1. **Food.** Rain and cold make the year good or bad, more so in dry country. Worn pasture, fields and herds take from it.
2. **Hunters.** They live on prey of the sizes they can take. Few prey means few hunters the year after, and fast-breeding prey bears more of them.
3. **Growth.** Each species grows toward what the year can carry, held back by its own number and by others that eat the same.
4. **People.** Hunting, fishing, cleared land and the killing of dangerous animals. What a people holds sacred is spared.
5. **Land.** Too many mouths wear the cover down, and it takes years to grow back.
6. **Movement.** Some of each kind cross to the districts next door. Now and then a few cross open water.

A species that reaches zero everywhere is written down as a `Loss` with its cause, and nothing brings it back except `introduce`. Seasonal migrants also shift within a pool of districts each season (`season`): toward the cold in summer and back in winter, or after the rain in hot country. The shift never changes the total.

**How a world gets its animals** (`assemble`). Each species arises in one place that suits it and spreads as far as it can walk, fly or swim. Lands a sea apart therefore hold different animals. Where a whole way of life is missing from a large land, such as hunters of large prey, some kind that suits it fills the place. Then the planet's own hard age is applied from the age of life's history (`EonHistory::survival`), and some species are lost to it. The herds of Living Resources (hill flock, great grazer, cold-country herd) start from the wild ranges that system placed.

A world saved before version 61 is given animals when it is opened, without a claim that they had been seen before (`State::natural` is false).

## People and animals

Everything here happens once a year, at the harvest (`yearly_wildlife`).

- **Food.** `Group::animals` holds four factors: game, fishery, pasture and fields. A country rich in game feeds foragers better than a hunted-out one, and plant raiders cost a village some of its crop.
- **Knowing.** A people first sees a species, then tracks it, then has a word for it. What feeds, frightens or robs them they learn soonest. The word is theirs. The species underneath has an identity that never depends on it. Words spread to daughter peoples and by contact, and stay in stories after the animals are gone.
- **Standing.** Game, feared, pest, sacred, kept or companion.
- **Keeping.** `Keep::bond` grows slowly while a people that knows a species lives beside it, has enough to eat, and has land that feeds it. At 0.35 there are tame ones, taken young from the wild. At 1 there is a domestic line that breeds. It takes from two generations to many, and hunger, moves and bad luck undo it. Species with `docile` 0 can be tamed one by one at most, and never bred.
- **Who keeps what.** A place needs the hands for each further kind (`hands_for`): a camp has them for one, a hamlet of under 150 people for none, a village of 250 for one, and each doubling adds one. What suits its land best comes first, and kinds that graze share the pasture. A people that leans away from an animal (`leaning_to`) does not take it from its neighbours. The three classic herds go by the rules of `sim/living.h`.
- **Lines.** Each `Lineage` has a people, a place, a year, a parent line and a name. Lines travel with settlers, neighbours and trade. A line another people takes over becomes their own, with its parent recorded. The wild population is counted apart.

**For the technology web:** `wildlife::services(state, group)` answers what a place's animals can do for it: `kPull`, `kCarry`, `kRide`, `kMilk`, `kWool`, `kGuard`, `kHunt` and so on. No technology is implied by it.

**Animals of the legendary biomes.** A species with `native` set lives only where that [legendary biome](legendary-biomes.md) holds the ground, needs no birthplace of its own, and is gone when the biome is. Ordinary species reach its edges and not its heart (`suits`). `Table::wonders` rebuilds the table when the biomes' ground changes. A place's masks have 64 bits, so 64 species is the most there can be.

**For the legendary beasts:** `wildlife::game_kg_km2` and `fish_kg_km2` say how much prey a district has. The ordinary animals neither spawn nor draw any beast.

## Near the camera

`step_wildlife` divides the ground near the camera into tiles and asks the snapshot how many of each species live there. A herd's place, size and animals come from the tile and the planet's seed, so going away and coming back finds the same herds. "Go and see them" uses the same rule (`wildlife_spot`), so the flight ends where a herd stands. Large animals are shown at 2.5 times their true density, because a true one would often leave an hour's flight empty.

Every animal stands on the drawn ground, tilted to it. It keeps off water it cannot stand in, steep slopes and buildings. Rivers past their mouth are on the map but not drawn, so they hold no fish and no waders. Over frozen water nothing swims. Herds feed, rest, walk on, flee what hunts them, and take off if they are birds.

Movement is baked: each model stores the pose of every vertex for each frame of its idle, feeding, walking, running, resting, flying and gliding clips in one texture, and the shader blends two of them. There are three levels of detail, and a change between two is dithered over a moment. `WildlifeView.MOST` limits how many animals are drawn at each graphics level.

**The long lens.** At the lowest height the wheel goes on to narrow the view, up to nine times, so that a hare can be watched from as far off as an ox (`CameraRig.lens`).

## The models

`wildlife.py` draws each kind of body once (`quadruped`, `bird`, `swimmer`, `crawler`, and a frog and a crab of their own) and a species gives its measures, colours and what is its own. A four-legged one starts from a plan in `PLANS`: the outline of its trunk, and its feet. `more=` adds folds and lumps to its shape, `marks=` paints its markings, `tufts=` says where long hair grows (`fluff=` for a bird's loose feathers).

Its head is one of the skulls in `HEADS` in `wildlife_heads.py`, named by `face_of=`: the outline of the face and the lower jaw from the side and from above, where the eye sits and which way it looks, how far its lids open, the shape of the pupil, and the kind of nose. The eyeball, the lids, the lashes, the whiskers and the bare end of the nose are shells of their own. `seat` sets the nose on the finished snout, so a longer or deeper muzzle needs no other change. The grid the solid is worked out on is closer about the head than over the body.

The body is one smooth solid, thinned to three levels of detail. Hooves, claws, bills, horns, ears, plates and long feathers are shells of their own with split normals, so they keep hard edges. Normals and hollows are read from the solid before it is thinned.

What a point carries, and what `animal.gdshader` does with it:

| Channel | Holds | Used for |
| --- | --- | --- |
| Colour | The paint, square-rooted, darker in the hollows | Colour |
| Colour alpha | 0 bare skin or scales, 0.5 hair or feather, 0.8 horn, hoof, claw, bill or shell, 1 eyes and noses | Roughness: hair 0.86, horn 0.38, noses 0.2, eyes 0.12 |
| UV | How strongly the species' pattern shows, and how long the hair is (for scales and feathers, how plainly they show) | Markings and relief |
| UV2 | Rows of scales or feathers, along and round the body | Relief |
| Custom 2 | Which way the hair lies, and how much open sky the point sees | Fur streaks, and shade between the legs and under the belly |

`cover` in a model's information says which relief it wears close to: fur, feathers, scales or a thick hide. Relief fades out with distance.

## Changing it

- **A model's look.** Change `wildlife.py`, run `tools/wildlife-assets.ps1 -Only <names> -Workers 8`, then `tools/wildlife-studio.ps1 -Only <names>`. The studio photographs each animal with the game's shader from the side, from ahead, the head close up, walking or gliding, and twice in black silhouette, in `build/wildlife-studio/`. `-Lod 1` and `-Pose walk:0.25` show other levels of detail and movements, `-Far 2` stands back from a pose that leaves the frame, and `-View head` shows only the head: from the side, from ahead, in silhouette and close to the eye. Look at the moving poses after changing a shape: a finger near another limb is easily pulled along by the wrong bone. All 45 take about 10 s once Godot has started. Check the final colours in the game as well.
- **A new species** is a row at the end of the table, a model in `wildlife.py` and a run of `tools/wildlife-assets.ps1`. Species are saved by their place in the table, so rows are only ever added at the end.
- **Tuning.** `build/sim_tests.exe -tc="diagnostic: wildlife*" --no-skip` prints each species on several worlds over 300 years, and a whole history with its stories. `SOCIETAS_SEEDS` and `SOCIETAS_YEARS` choose which.
- **Pictures.** In a views file for `tools/settlement-shots.ps1`, `"animal": "lyrehorn"` finds the nearest herd, `"kept": true` with `"group"` a village's own animals, `"doing": "flying"` waits until they fly, `"follow": true` keeps a film on them and `"lens"` narrows the view.
