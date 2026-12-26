# The Age of Life, second pass: close views that are scenes of their own

**Date:** December 25, 2026. **Source:** `main` at `6fe3d61` (PR #115 to #117 merged). **Branch:** `t3/age-of-life-cinematic`. **Machine:** Ryzen 7 7800X3D, Radeon RX 9070 XT, Windows 11, High preset.

The [first pass](age-of-life.md) built the journey. This one is about what the player sees when the camera arrives. How it works now is in [the age of life](../age-of-life.md).

## In one minute

- **The overlay is gone.** Where the journey comes down to a place, the film cuts. Something that belongs there sweeps across the picture (the line of the sea, a wave, blown snow or dust, a tree, smoke), and behind it stands a full-screen scene with its own camera, light and sky. Nothing of the planet shows through it, and the planet is not drawn while the scene covers it. Another sweep leads back to the same spot.
- **Each age looks like itself.** Cells dividing in the sea; tidal flats rusting while the sky turns from tawny to blue; an animal walking out of the surf; an ice front, a shrinking lake or a year of extremes; people at work. No two chapters share a scene.
- **Each world has its own film.** Scenes are chosen from what the planet is like at that place when the chapter happens, the player's changes included. There are 24 make-ups: 5 for first life, 3 for oxygen, 5 for life ashore, 4 for a hard age and 7 for the first people. Of 35 worlds I surveyed (seven kinds, five seeds each), 31 would get a combination of their own. Where two worlds do share a make-up, light, water, sand, plants and horizon follow each planet, and its seed decides the hour of the day, the season in a cool river wood, and from which side a scene is filmed. Counting the hours, no two of the 35 are alike.
- **The forest flight is as it was.** It has no cut. Its path, speed and growth are those of `main`.
- **Every way through still works**: watch, shape, undo, look back, pause, faster, skip, reduce motion, save and load.

## See it

**The same moments on `main` and now,** on the water world:

![First life, landfall and the ice age, before and after](age-of-life-second-pass/before-and-after.jpg)

**The way in.** Above, `main` fades the people in over the land. Below, dust blows across, and the scene stands behind it.

![The overlay on main, the cut now](age-of-life-second-pass/overlay-and-cut.jpg)

**Four worlds, chapter by chapter:**

![Six chapters on four worlds](age-of-life-second-pass/four-worlds.jpg)

**First life beside oxygen, and four hard ages:**

![First life and oxygen side by side, and the four hard ages](age-of-life-second-pass/ages-apart.jpg)

**The seven camps of the first people,** each as it opens and as a whole. The river wood is shown twice, as two worlds with different seeds get it:

![Seven camps](age-of-life-second-pass/first-people.jpg)

**The forest flight,** the same seconds on `main` and now. The clouds are elsewhere, because the weather is not part of the film:

![The forest flight on main and now](age-of-life-second-pass/forest-flight.jpg)

**Films,** with sound:

| Film | What it shows |
| --- | --- |
| [Earth-like world](age-of-life-second-pass/earth-like.mp4) (5:27) | A reef in warm shallows, rusting flats under a low sun, a beach, an ice age, a camp in a river wood |
| [Water world](age-of-life-second-pass/water-world.mp4) (5:24) | Life begins at hot springs beside a volcano. Steaming flats, white sand, an ice age, a lookout over a warm plain |
| [Tilted world](age-of-life-second-pass/tilted-world.mp4) (5:27) | Extreme tilt: tall columns on a dim sea floor, pale banks in a lagoon, a rocky shore at sundown, cold woods, years of deep winter and hot summer, a camp above the clouds |
| [Warm world](age-of-life-second-pass/warm-world.mp4) (5:23) | Lone mounds on a sandy floor, landfall at a river's mouth, and a drought: a lake dries out, the herd finds the last spring |
| [An edited run](age-of-life-second-pass/edited-run.mp4) (5:53) | The Earth-like world again, shaped at two stops. The steps are [below](#the-edited-run) |
| [The forest flight](age-of-life-second-pass/forest-flight.mp4) (0:36) | From the first film, sharper |
| [Reduce motion](age-of-life-second-pass/reduced-motion.mp4) (0:45) | The journey in stills and fades |

They were recorded offline at a fixed 30 frames a second. They show what is drawn and heard, not how smoothly it runs: that is under [Performance](#performance).

## The edited run

Anyone can repeat it from [the Earth-like world](age-of-life-second-pass/worlds/earth-like.societas).

1. At **First life**, choose **Shape this age** and raise a shield volcano off the coast at 13°N, 12°E (60 km wide, 3,000 m high). The band says: "What this changes: The first great growth will be forest that rests in the dry season at 9°N, 169°E."
2. Raise a second one at 13°N, 171°E (50 km, 2,500 m), where life is to come ashore, and choose **Let time go on**.
3. At **Forests under a warm rain**, shape again: sink a basin at 36°N, 147°E (330 km, 3,000 m deep). The band says: "In the hardship ahead, life will find its refuge at 47°N, 61°E instead of 47°N, 57°E."
4. Choose **Let time go on** and watch to the end.

![The same world left alone, and shaped](age-of-life-second-pass/edited-run.jpg)

The flats of the oxygen age are now strewn with dark lava rock: the first volcano has burnt out by then. Life lands on dark sand, with the second volcano long burnt out behind it. The basin has let the sea in, so the first people work flint on a shore instead of in a river wood. In this film the edits are made by a script, through the same commands the tools give.

## What was found on the way

Watching the films frame by frame turned up faults that a still picture does not show. Most were on `main` too, and their fixes help the whole game.

| Fault | Where | Now |
| --- | --- | --- |
| Needle mountains and pits for a second or two after a load: the river beds of the planet before, cut into the new one | `main` | Rivers of another planet are never used |
| While the camera climbs, the land flipped to a coarse version of itself for a frame, about four times a second | `main` | The finer tiles stay until the coarser ones are built |
| A dark patch with straight edges on the land for 0.7 s on many lifts and descents | `main` (#115) | The dissolving tiles no longer cast a shadow on the ground under them |
| The land changed in one frame when the flight left a hard age | `main` | It changes over the first second and a half of the climb |
| Up to a quarter of a second of standstill when the land was laid out anew under a moving camera | `main` | The camera no longer waits for work that will be thrown away |
| Stalls of 1.3 and 2.0 s on the first descent ever made on a machine, 0.3 s at the first waterfall, and 0.2 to 0.9 s at the first wood | `main` (#115) | Drawn once behind the title: see [Performance](#performance) |
| Stalls of 0.1 to 0.4 s when a wood came into view for the first time | `main` (#115) | The groves are made behind the title |
| Stalls of up to a quarter of a second on the way down to a shore | `main` | The rivers there are laid out while the flight is on its way |
| A save made at a rest opened on blurred ground, then cut to its close view | This branch | It opens out of the dark, on the finished picture |
| Struck stones made no crack, only a dull tail 0.2 s late | `main` | The crack falls on the frame where the stones meet |
| With **Reduce motion**, trees popped in after the fade, and the oxygen flats and the first people's camp were never shown | This branch (not checked on `main`) | The dark waits for the trees, and each close view is shown as a still |
| A black, flat-topped hill behind the camp in the cold | This branch | Snow and haze on it, and a broken skyline |

## Checks

| Check | Result |
| --- | --- |
| Native suite | 587 tests pass |
| Script check, smoke, opening and flow | Pass, 782 checks. The flow test now also goes through every close view, resizes the window in one, skips out of one, saves and loads in one, and does all of it with **Reduce motion** |
| Sound | Pass. The crack of the stone falls on the frame where the stones meet |
| Films | Five whole journeys and one with **Reduce motion** watched as sheets of stills at two pictures a second; every sweep frame by frame. The outgoing picture stands on one side and the incoming one on the other in every frame |
| Music | Each chapter's piece starts within a tenth of a second of its place in the film. All films sound about as loud (−24.3 LUFS), never clip and are never silent |
| Watched, skipped or left alone | The same world comes out (saves compared, and `ages_test.cpp`) |
| Forest flight | Tree for tree and second for second as on `main`. Only the clouds differ |
| Flicker | Counted with the flash check on 60 pictures a second. Lifting off on the water world: 2 changes a second at most, 4 on `main`. In the close views: 3 at most, which is the limit |

**A failure on the way.** The flow test failed twice with 15 checks. It gave the look back through all ages 16 s, and the wait in the dark for a grown land (under [Limits](#limits-and-open-points)) had made that a moment too short; the other 14 followed from that one. The test now works its time out from the longest wait the game allows. No check was changed or left out.

## Performance

The whole journey on the Earth-like world, in real time with sound, 1920 × 1080, **High**, with nothing else running:

| | `main` (at #116) | Now |
| --- | --- | --- |
| Length | 4:15 | 5:11 |
| Average frame | 17.2 ms | 16.9 ms |
| 99 of 100 frames are shorter than | 32.2 ms | 26.2 ms |
| Frames over 50 ms | 16 | 7 |
| Longest frame | 182 ms | 65 ms |
| Forest flight, average | 18.1 ms | 17.5 ms |
| Graphics memory, most | 1.45 GB | 1.52 GB |

One run of `main`, and one of the final code. The journey is a minute longer because the close views are given time.

**One pause that did not come back.** An earlier run, just before the last changes to the scenes, gave the same averages but stood still for 156 and 137 ms in the forest flight. The game was idle and built nothing new in those two frames; the graphics card alone was busy. The final run took no more than 42 ms anywhere in that flight, so I take it for another program on this machine. If you see the flight stop there, I am wrong.

**The first journey on a new machine.** The graphics driver builds what it needs for a thing the first time it is drawn. I imitated that with shaders the driver had never met, just before the last changes to the scenes. `main` stood still for 1.3 and 2.0 s on the first descent and 0.3 s at the first waterfall. Now one stall is left: 0.35 s high above the planet, on the way down to first life, when its close view is set up. All other frames stay under 85 ms. The rest of the work has moved behind the title screen, where the first wood alone costs 0.6 to 0.8 s.

## Limits and open points

- **Nobody has played it yet.** I watched the films and stills; how it feels in the hand, and whether it moves you, is yours to judge.
- **One machine.** Everything here ran on the PC named above. Medium and Low were looked at (the tilted world's close views), not timed.
- **The deep vents are a scene you may never see.** None of the 35 worlds I surveyed starts life in deep water, so only the workbench has shown them.
- **18 of those 35 worlds have no hard age,** as on `main`: the simulation finds none there. Their films are one chapter shorter.
- **Some scenes are shared.** The Earth-like and the water world in the films both get the beach and the ice age. Place, light, sand and seed differ; what happens there does not.
- **After a reload,** a look back reads a finished chapter's place from the land as it stands now. If you changed that land in a later age and then loaded a save, the scene can be another make-up than the one you first saw. Until you reload, it stays as it was.
- **The first descent on a new machine still stops for a third of a second:** see [Performance](#performance).
- **In the dark for up to 4.5 s.** Skipping into the forest, or reaching it with **Reduce motion**, waits for the rivers and trees of that age. They used to pop in before your eyes.
- **Seen, on `main` too, and left alone:** rivers that run straight and side by side on some worlds (half a minute into the warm film), and a hard edge in the colour of the sea on the last approach over the water world.

## Playtest guide

1. **Watch one through, with sound.** Load `earth-like`, choose **Begin the age of life**, then **Leave it to nature**, and at each stop **Observe and continue**. About five minutes. Do the sweeps feel like cuts in a film? Is each scene on screen long enough?
2. **The forest flight.** It should be exactly the one you liked.
3. **Another world.** Load `tilted-world` or `warm-world` and do the same. Is it a different film?
4. **Shape one.** Follow [the edited run](#the-edited-run), or drown the coast where life is to land. Do the later scenes follow?
5. **Break it.** Skip, go faster, pause and resize the window in the middle of a sweep. Save at a stop, quit, load.
6. **Reduce motion**, in the options. Every scene should still be there, as a still.
7. **Your own planet**, the stranger the better.

## How to run it

```powershell
git checkout t3/age-of-life-cinematic
git lfs pull
powershell -File tools/setup-worktree.ps1   # only in a new worktree
powershell -File tools/build.ps1
godot --headless --path game --import
godot --path game
```

To start from the worlds in the films, copy them among your saves first. They then stand under **Load Game**:

```powershell
copy docs\sprints\age-of-life-second-pass\worlds\*.societas "$env:APPDATA\Godot\app_userdata\Societas\saves\"
```
