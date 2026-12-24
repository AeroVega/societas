# The Age of Life: a journey through the planet's natural history

**Date:** December 23, 2026. **Source:** `main` at `cfa8242` (PR #94 and #95 merged). **Branch:** `t3/interactive-age-of-life`. **Tested build:** `fcb59f7`; the commits after it add only this report, its pictures and its worlds. **Machine:** Ryzen 7 7800X3D, Radeon RX 9070 XT, Windows 11, High preset.

The short film between the commit and the first people is gone. In its place the player flies through the natural history of the planet they made, over that planet, and can stop at each great change to reshape the land for what comes next. How it works, what each age allows and how to change it is in [the age of life](../age-of-life.md).

## See it

| | |
| --- | --- |
| ![The world we made](age-of-life/orbit.jpg) | ![First life](age-of-life/first-life.jpg) |
| ![Oxygen fills the air](age-of-life/oxygen.jpg) | ![Life comes ashore](age-of-life/shore.jpg) |
| ![The forest rising](age-of-life/forest-rising.jpg) | ![The same forest seconds later](age-of-life/forest-grown.jpg) |
| ![The hard age](age-of-life/herd.jpg) | ![The first tool users](age-of-life/camp.jpg) |
| ![First life on a water world](age-of-life/water-first-life.jpg) | ![Its ice age](age-of-life/water-ice-age.jpg) |
| ![Its land turned green](age-of-life/water-green.jpg) | ![A strait cut at first life](age-of-life/edit-strait.jpg) |

**Clips,** with sound:

| Clip | What it shows | Filmed at |
| --- | --- | --- |
| [Earth-like world, whole journey](age-of-life/earth-like.mp4) (4:55) | Seven chapters, from orbit to the naming of the people and into Sandbox | `8cd7b25` |
| [Water world, whole journey](age-of-life/water-world.mp4) (5:02) | A different world: scattered land, an ice age in place of the drought, and into Chronicles | `8cd7b25` |
| [An edited run](age-of-life/edited-run.mp4) (2:44) | Two stops to shape the world, and what came of them. The steps are [below](#the-edited-run) | `6cf0f55` |
| [The flight over the forest](age-of-life/forest-flight.mp4) (0:38) | The same passage of the first clip, in a sharper copy | `8cd7b25` |
| [Reduce motion, and straight to the first people](age-of-life/reduced-motion.mp4) | The fades from rest to rest, and the short way | `6cf0f55` |

They were recorded offline at a fixed frame rate, which takes several times as long as play. They show what is drawn, not how smoothly it runs, and the land has more time to load than in play. Smoothness is under [Performance](#performance). Commits after `8cd7b25` changed what an edit does to the future and how pipelines are built. They change nothing in a journey without edits.

## What changed

- **The ages are now part of the simulation.** Between the commit and the first people the world is in an era of its own. The simulation works out the chapters from the planet's climate, land and life, holds the one that has been reached, and saves it. The camera, the words and the music follow it.
- **Each world has its own story.** Places, dates, causes and habitats come from the planet. A hard age appears only where the planet's climate brings one, and may be an ice age, a drought or a wandering tilt.
- **Two ways on at every stop:** *Observe and continue*, or *Shape this age* with the worldbuilding tools that age allows. A band says what the changes would do to what lies ahead. What has been lived through is never rewritten.
- **An edit reaches as far as it should.** Land stays changed. A warmed, cooled, wetted or dried region holds through the next age and has faded by the one after. A change on the far side of the planet moves nothing.
- **Watched, skipped or sped up, the world is the same.** The first people appear once, at the end.
- **The way into Part Two** ends at the first people's fire and over their land. The page where they are named says how their homeland came to be and offers to show the ages again. Sandbox and Chronicles start from there as before.
- **Six close views** built for this: the shallows, deep vents, the bloom, the shore, the herd and the camp, with new Blender models.
- **Nine pieces of music** on the three notes of First Light, and new sounds for wind, surf, the sea and stone.
- **Saves are version 54.** Versions 51 to 53 load. A world saved before the commit has the whole journey ahead of it. One whose people are already there plays on.

## The edited run

This is the run in the clip. Anyone can repeat it from [the Earth-like world](age-of-life/worlds/earth-like.societas).

| Clip | Step | What the simulation answered |
| --- | --- | --- |
| 0:04 | At **First life**, *Shape this age*. **Basin**, 450 km and 1,500 m, on the coast at 5°N 158°E, where life would come ashore | "Life will come ashore at 9°S, 174°E instead of 5°N, 158°E. The first great growth will be tropical rainforest at 3°S, 165°E." |
| 0:24 | **As it was** | Everything is back |
| 0:30 | **Strait**, 300 km and 2,000 m, through the great continent from 9°N 15°W by 45°N 12°W to 60°N 40°W | "76.1% of the land can grow green, up from 73.7%." |
| 0:40 | *Let time go on* | Oxygen and the landing pass. The strait is there in every later view from orbit |
| 1:36 | At **Forests under a warm rain**, *Shape this age* again. **Warmer**, 4,500 km, at 51°N 116°W and at 61°S 121°W | "“The rains fall short” no longer lies ahead: life will not meet that hardship. 77.7% of the land can grow green, up from 75.8%." |
| 1:52 | *Let time go on* | The drought does not come. The journey goes from the forest straight to the first people: six chapters instead of seven |
| 2:34 | The people are named, Sandbox begins | The strait is still there |

![The coast drowned, and what it would do](age-of-life/edit-drowned.jpg)
![Warmth laid before the drought](age-of-life/edit-warmer.jpg)

Rain over the same cold land was tried too. There it turned the drought into an ice age.

## Checks

| Check | Result |
| --- | --- |
| Native tests | 554 of 554 cases, in four parts at once and the 6 timing cases by themselves |
| Bounds-checked native tests (the CI subset) | 245 of 245 cases, 2,389,497 assertions |
| Smoke, opening and audio tests | Pass |
| Flow test | Pass, 439 checks, on the tested build. **One of today's runs failed one check**: see below |
| Launcher `go vet` and tests, repository hygiene, documentation links | Pass |
| Exported `Societas.exe`, played by script through the whole journey with an empty user folder | Pass |
| `export-playtest.ps1` as a whole | **Fails, as it does on `main`.** Both stop at "The handoff is missing", then "Failed to prepare Stories of the Aru". The game, its data and the DLL are written before that |

**What the new tests hold.** `ages_test.cpp` (14 cases): the chapters of many kinds of world; watched, skipped and committed in one go give the same save byte for byte; an edit changes only what lies ahead; undo and *As it was*; saves at every rest and among the tools; every locked tool refused; a homeland that no longer works; two saves made by `main` before this branch, one before the commit and one after. `flow_test.gd` plays the journey through the interface, with a save and a load among the tools, a look back that changes nothing, reduced motion, the way straight on, both modes' start, and the height of every flight over the land.

**The failed flow run.** "The paused survey Time is identical after reopening" failed once, with three other tests running beside it. It is a Part One check of code this branch does not change. It passed in two full runs since, and in twelve partial runs under load, six of them on `main`. The likely cause is that a paused world can still settle its winds a few ticks after the survey is read. That is not proven, and nothing was changed for it.

**Owner's saves.** Read-only copies of four real version 51 saves load, and the one made before a commit plays through the ages.

## Performance

**Frames.** The exported game at 2560 × 1417, vertical sync at 60, the Earth-like world watched from start to finish (273 seconds, 15,860 frames; three frames in which the test saved a screenshot are left out).

| | Median | 95% | 99% | Worst | Over 25 ms | GPU median / 95% |
| --- | --- | --- | --- | --- | --- | --- |
| Whole journey | 16.7 ms | 19.9 | 28.1 | 66 | 225 | 8.6 / 17.8 ms |
| Circling the planet | 16.7 | 16.9 | 19.1 | 52 | 14 | 3.4 / 9.6 |
| Flight over the forest | 16.8 | 27.3 | 34.6 | 62 | 113 | 15.2 / 17.4 |
| Way down to the first people | 17.0 | 20.8 | 34.2 | 54 | 48 | 13.3 / 18.6 |
| At rest | 16.7 | 18.8 | 20.1 | 36 | 5 | 12.3 / 17.3 |

The forest flight is the least even part: about one frame in seventeen comes late while trees and terrain are built ahead of the camera.

**The first time on a machine.** The graphics driver has nothing ready then. On `main`, the first zoom from orbit to the ground stops the picture six times, 8.8 seconds in all. In an earlier build of this branch the whole journey stopped 17 times for more than a tenth of a second, 16 seconds in all. The cause was in the game, not in the new scenes: Godot builds pipelines ahead for the multisampling level in the project's settings, which was not the one the presets use, so each was built again when it was drawn. With that put right, the same zoom stops once, for 0.9 seconds. The whole journey stopped twice, for 0.3 and 0.6 seconds, and the longer of those has been removed since. This helps Part One and Part Two as well.

**Against `main`,** the same new world taken to its people, exported builds:

| | `main` | This branch |
| --- | --- | --- |
| Part One from orbit: frame / GPU median | 16.7 / 3.1 ms | 16.7 / 3.5 ms |
| Low over the homeland: frame / GPU median | 16.7 / 12.9 to 13.8 ms | 16.7 / 13.8 ms |
| Peak memory, two runs | 1,880 and 1,545 MB | 1,746 and 1,748 MB |
| Video memory, low over the homeland | 809 MB | 847 MB. 1,310 MB at most during the journey |
| From the commit to the first people, without a stop | 1.14 s | 1.74 s |
| Save before the commit / after it | 7.4 / 10.2 MB | 7.4 / 10.2 MB. In the ages 12.3 MB, or 24.6 MB with a change to take back |
| Exported pack | 77.9 MB | 92.4 MB |

**What each step costs.** All of it runs beside the picture, while the camera circles: beginning the ages 1.0 s; the next chapter 0.2 to 0.4 s, the last 0.95 s; working out what a change would do 1.9 to 3.1 s; going on after a change to the land 2.6 to 3.2 s, after a warmed or watered region 3.3 to 5.0 s.

`performance_test` passes its 33 ms budgets: 25.6 ms at a million years a second, 14.2 ms at 30 years a second in Part Two.

## The music, listened to

GPT 6.3 Astra listened to the score twice, as you suggested. Its 12 notes from the first listen and 6 from the second were all applied. The last six have not been heard again. It heard the pieces in mono at 16 kHz and outside the game, so how they meet in play is still for a person to judge.

| Piece | Second listen, of 10 |
| --- | --- |
| The first people | 9.0 |
| A world takes root | 8.9 |
| Oxygen | 8.5 |
| First life | 8.4 |
| The world we made, a hard age | 8.0 |
| Round the planet: two flights | 7.9 and 7.5 |
| Life ashore | 7.8 |
| Sounds: stone, under the sea, surf, the plunge | 8.0, 8.0, 7.6, 6.8 |

## Limits and open points

- **No person has played it yet** apart from the scripts and the checks of the pictures. Whether it is as moving the second time is for you to judge.
- **The deep vents have not come up by themselves.** No world tried here starts life there. The view was built and checked by forcing it.
- **Close views are a stage laid over the planet.** The ground at the camera's feet is modelled. The land and sky behind it are the real planet's.
- **Four worlds were studied closely** (Earth-like, water world, and seeds 6 and 9), and more kinds in the native tests. A strange enough planet could still give a dull sight for *The world we made*.
- **Rivers drawn as straight lines** from high up, and night over some homelands at the hand-over, are as they were before.
- **One machine.** Low and Medium were not timed on slower hardware, and no controller was tried.
- **Complex life and mass extinctions** are not told: the simulation cannot show their causes yet. That stays on the [roadmap](../../ROADMAP.md).

## How to run it

```powershell
git checkout t3/interactive-age-of-life
git lfs pull
scons platform=windows use_mingw=yes
godot --path game
```

To start from the worlds in the clips, copy them among your saves first. They then stand under **Load Game**:

```powershell
copy docs\sprints\age-of-life\worlds\*.societas "$env:APPDATA\Godot\app_userdata\Societas\saves\"
```

| World | What it is |
| --- | --- |
| [earth-like](age-of-life/worlds/earth-like.societas) | Seed 1, Earth-like on every axis, before the commit |
| [earth-like-forests](age-of-life/worlds/earth-like-forests.societas) | The same, at rest after the forest flight |
| [water-world](age-of-life/worlds/water-world.societas) | Seed 4 with the water world preset, before the commit |

## Playtest, about 20 minutes

1. **Watch one through.** Load `earth-like`, choose **Begin the age of life**, then **Leave it to nature**. At each stop choose **Observe and continue**. It takes about five minutes. Look at the forest flight, and at the move from the camp to the naming.
2. **Shape one.** Load `earth-like` again and follow [the edited run](#the-edited-run), or anything you like better. Does the band tell you enough about what you did? Point at a locked tool: does it say why?
3. **Break it.** At **Life comes ashore**, drown the coast life landed on, or the whole homeland. The band should say what is lost, and time should not go on if no home is left.
4. **Leave and return.** Save among the tools, quit, load. You should be where you were, with **As it was** still working.
5. **Hurry.** Use `+`, `Esc` and **Straight to the first people**. Then open **See the ages again** from the page where the people are named.
6. **Your own planet.** Make a strange one in Part One and take it through, once into Chronicles and once into Sandbox.
