# First Light: opening, identity and planet formation

**Date:** December 23, 2026. **Source:** `main` at `41021c4` (PR #93). **Branch:** `t3/golden-planet-opening`. **Tested build:** `5ac5d08`, and the commit that adds the made mark and the score for [the second pass](#second-pass-the-mark-and-the-score). **Machine:** Ryzen 7 7800X3D, Radeon RX 9070 XT, Windows 11, High preset.

The game used to open on an illustrated landscape, cut to a flat page of presets, then cut to a dark ball that filled in after about three seconds without a frame. It now opens in the young system the planet will form in, and stays there until the player has the planet. How it works is in [the opening](../opening.md).

## Before and after

| | Before | After |
|---|---|---|
| Title | ![The old title](first-light/before-title.jpg) | ![The new title](first-light/title.jpg) |
| New game | ![The old page](first-light/before-new-game.jpg) | ![The new page](first-light/new-game.jpg) |
| Create planet | ![The old first second](first-light/before-first.jpg) | ![Twelve moments of the film](first-light/formation.jpg) |
| Part One | ![The old first view](first-light/before-part-one.jpg) | ![The new first view](first-light/part-one.jpg) |

**Clips,** each with sound, from the splash to the first drag and zoom in Part One:

- [Before](first-light/before.mp4)
- [Seed 1, Earth-like](first-light/formation-earthlike.mp4), with ten seconds of the idle menu
- [Seed 7, a dry, tidally locked super-Earth with an extreme tilt](first-light/formation-super-earth.mp4)
- [Skipped with Esc](first-light/skipped.mp4)
- [With Reduce motion](first-light/reduced-motion.mp4)

They were recorded offline, all but the first with the made mark and the score, at a fixed 60 frames a second, which takes about five times as long as play. The simulation keeps its own time, so after the hand-over the planet's seasons pass faster in the clips than in the game. The clips show what is drawn, not how smoothly it runs; that is under [Performance](#performance).

## What changed

- **One place, four screens.** The star, disc, dust and rocks are one 3D stage that stays while the title, New Game and the film change over it. Watched through, there is no cut between the splash and Part One.
- **The mark.** The supplied emblem is the title, with nothing added to it. The supplied icon is on the window, the playtest build's `Societas.exe` and the launcher, in nine sizes from 16 to 256 pixels.
- **New Game** keeps every choice it had: seeded, template and blank slate, the seed, Random, the six axes and Earth-like. It makes no planet until Create planet, and Back or `Esc` returns to the title.
- **The formation film** runs 38.5 seconds. Debris gathers, three great bodies strike, the last one melts the planet through, and the crust clears off the planet the player asked for: its elevations decide what shows first. The camera stops where Part One's camera stands, then the interface fades in and time starts.
- **The film can be skipped** with the cancel key or the button at the lower right, turned off under **Options > Planet formation**, and is replaced by a short fade with **Reduce motion**.
- **Loads, stories and tool runs** never play it.
- **Sound.** A low pad under the menu, swells and impacts, with [the score](#second-pass-the-mark-and-the-score) over them.
- **A fault found on the way.** Setting the shadow quality made the renderer drop every pipeline it had built, even when the value had not changed. Every game start did this. It is now set only when it changes.

## Second pass: the mark and the score

After seeing the first version the owner asked for two things: a mark that is made instead of faded in, and music with more depth and layers.

![Ten moments of the mark, half a second apart](first-light/mark.jpg)

**The mark** is put together in five seconds, all of it at once. The planets run round their orbits and draw them, the tree grows from a shoot and opens leaf by leaf, two houses go up stone by stone, the river comes down its bed, the hills engrave themselves and the name is poured. It ends as the emblem that was there before. The 703 parts are cut from the supplied picture and each stops exactly where it was cut. With **Reduce motion** the whole mark fades in as it did.

**The score** is new, for the opening and for the game: 15 pieces for a synthesized orchestra, 17 MB in all. Violins and plucks still lead. Under and around them are violas, cellos, basses, horns, low brass, choir, a solo fiddle, bells and drums, in one hall. The title has a piece of 102 seconds. The film's music is in six parts, each started by its own cue. Part One and Part Two have five pieces between them, with quiet and one of the old plucked lines in between. Those pieces play as three stems, so hunger thins them and coming close to a village fills them. The old plucked lines and event signals are kept, and good or bad news now has a chord under it. [The opening](../opening.md#the-score) lists every piece.

**A fault made and fixed on the way.** A skipped film jumps to its end, and gave every cue it had passed at once. That was silent before, but would have started five pieces together. A skip now gives only its own cue and the last one, and `opening_test.gd` checks it.

| Check of the second pass | Result |
|---|---|
| Smoke, opening, flow and audio tests, documentation links | Pass. The first run of the opening test stopped on a mistake in its new check, which read the sound system that headless runs do not have. |
| Opening test, new checks | The mark's last part is in place at 4.99 s, before the whole picture takes over at 5.15 s. Each way through the film gives the right cues. |
| Audio test, new checks | Every piece is there, its stems are equally long, and it sounds without clipping. |
| The four saves | Still the same byte for byte, 6,637,857 bytes |
| The splash at 60 fps | Median 16.7 ms, worst 17.5 ms in the last two runs. Placing the parts takes 1.3 to 2.8 ms of a frame. |
| The splash with its shaders altered so that the driver could reuse nothing | No frame over 27 ms while anything moves, in three runs |
| The exported pack, played by script | Plays the mark and the score. In one of three runs a frame took 237 ms near the end of the mark. That was the first run with an empty user folder, while two films were being recorded on the same machine. It did not come back. |

The native tests were not run again on this machine, because no C++ changed.

## Checks

| Check | Result |
|---|---|
| Native tests | 507 of 507 cases, 3,189,190 assertions, in 24 parallel ranges |
| Bounds-checked native tests (the CI subset) | 223 of 223 cases, 2,346,968 assertions |
| Smoke test | Pass |
| Opening test (new, part of `smoke-test.ps1`) | Pass |
| Flow test | Pass, 390 checks. One run failed 3 checks while another worktree's flow test was using the same `user://test_saves/`; two runs with a user folder of their own passed. |
| Audio test, launcher `go vet` and tests, repository hygiene, documentation links | Pass |
| Exported `Societas.exe`, played by script from launch to Part One with an empty user folder | Pass |
| `export-playtest.ps1` as a whole | **Fails, as it does on `main`.** See the limits below. |

`game/tests/opening_test.gd` plays the menu by keyboard, goes to New Game and back, then makes the same planet four ways: watched, skipped, with Reduce motion and with the film turned off. The four saves are the same byte for byte (6,637,857 bytes) at tick 0. It also checks that no planet exists before Create planet, that the stage is gone afterwards, that a second and third game leave the same number of nodes and no orphans, that a load plays no film, and that a template and a blank slate work.

Seen in the running game: the title and New Game at 2560 × 1417, 1920 × 1080, 1280 × 720, 1024 × 768 and 2400 × 1000 (at the two smallest, the list of axes scrolls), the films of three planets, both short paths, and the icon at 16, 32, 48 and 256 pixels.

## Performance

At 2560 × 1417 with vertical sync off.

| | Before | After |
|---|---|---|
| Title, as shipped | 1.75 ms a frame, about 570 fps, uncapped | 16.6 ms, held to the screen's 60 fps (p99 17.0, worst 17.1) |
| Title, cap removed: frame / GPU | 1.76 ms / 0.49 ms | 1.81 ms / 1.53 ms |
| Title, video memory | 63 MB | 443 MB, because Part One is being read ahead |
| Part One from orbit, mean of two runs: frame / GPU | 1.75 ms / 1.44 ms | 1.72 ms / 1.42 ms |
| Part One, video memory | 709 MB | 590 MB |

**During the film,** at 60 fps, 8 of about 2,400 frames took longer than 25 ms. Six are in its first 0.7 seconds (worst 112 ms), while Part One is put together behind it. Two are under the flash of the first impact (205 and 60 ms), where the planet is put on the globe.

**The first time on a machine** the graphics driver has nothing ready. That stopped an earlier version for 1.95 seconds under the last impact. Everything the film brings on is now drawn once out of sight while the splash stands still. With every shader altered so that the driver could reuse nothing, the longest stop in the exported game's film is 204 ms, under the first impact, and 55 ms under the last.

## Limits and open points

- **`export-playtest.ps1` and `package-release.ps1` stop at "Failed to prepare Stories of the Aru".** `tools/first_rains.gd` finds that the two futures of that story no longer tell what it expects. Unmodified `main` at `41021c4` stops at the same line, so this sprint did not cause it and does not change the stories. `Societas.exe`, its data and the first story are written before it stops, and that is the build tested here. `story_test.gd` and `generation_test.gd` need all four stories and could not be run in full.
- **The exported `Societas.exe` is unsigned.** Putting an icon in the file removes Godot's own signature.
- **A controller** works through Godot's standard menu actions. It has not been tried with a real one.
- **The music was not heard.** It was checked by its loudness, spectrum, voice leading, clashes between chord and melody, and by where each cue falls. Whether it is good to listen to is for the owner to judge.
- **The instruments are computed,** from no recording. The solo fiddle is the likeliest to give that away.
- **One machine.** The Low and Medium presets draw fewer rocks and thinner dust, but have not been timed on slower hardware.
- **The first three-quarters of a second** of the film still have uneven frames, as measured above.

## How to run it

```powershell
git checkout t3/golden-planet-opening
git lfs pull
scons platform=windows use_mingw=yes
godot --path game
```

Choose **New Game**, then **Create planet**. `Esc` skips.
