# Societas

A real-time god game on a planetary scale. Start with a lifeless rock, shape its oceans, orbit and continents, and watch life, culture and civilization grow out of the world you built, in the spirit of *Guns, Germs, and Steel*.

> **Status: pre-alpha.** The playable prototype covers planet shaping, first life, an eon transition and the first societies, with geography driving their fortunes. Development now focuses on deeper society systems, persistent history and a more legible world.

## What it is

- **Geography drives everything.** The shape of continents, oceans and climate decides how life evolves, how easily a society progresses, how its culture forms and which cultures come to dominate.
- **You shape the stage, never the actors.** Every power you have works through the physical world. A mountain range is a migration barrier early on, a copper source later, and a coal field after that. You never place an ideology.
- **A fully customizable planet.** Hot, cold or Earth-like, with control over oceans, distance from the sun and orbit.
- **Real time, from eons to years.** Time speeds up through geological ages and slows during society play, so worldbuilding and local decisions unfold at different paces.
- **Zoom from sandbox to surgical.** Stay zoomed out and hands-off, or make precise tweaks to one region to nudge the story.
- **An invisible god.** Your actions leave fingerprints on culture, so a flood you cause can become a sacred myth, but nobody ever learns you exist.

## How it plays

You set the planet up, press play, lean back and watch, and step in when something big happens or when you choose to make it happen.

The game has two parts:

1. **Part 1, worldbuilding:** shape the oceans, orbit, spin, star, moon and land. The globe shows how those changes affect the people who will live there.
2. **The eons:** when you commit, the planet locks and billions of years pass as a film: first life, oxygen filling the air, life coming ashore and greening the land, until the first species that makes tools appears.
3. **Part 2, intelligent life:** name the species and watch bands pitch shelters, tend hearths and carry food back to camp. Some move with the seasons and return to their caches. Where supplies and shelter carry people through lean seasons, they can build homes and stay by productive waters, hunting grounds, pasture or fields. The game warns you when a dry year, a flood, a cold year or crowding is coming. You may answer through the weather or by moving a river, with mana their history earns. Geography sets groups apart into peoples who trade or raid when they meet. Villages trade goods by road, along rivers deep enough for boats and, once they have the timber and fiber, by sea; close up, the harbours, carts and porters move only for what really moved. Villages work out practices such as granaries, canals and palisades from their own troubles or hear of them along their routes, and a people's beliefs, speech and way of deciding, from elders to a chief, grow from what befell it.

Between interventions you play detective: zoom into regions, read the **living chronicles** (the voices of individual people, which hint at what the geography is doing to them), and catch problems early, before a quiet volcano becomes an emergency. The living-world scoreboard rewards a society that does well for everyone: population, the prosperity of its poorest people, and happiness. A proposed world-legacy measure is intended to capture the depth and diversity of the history that unfolds, including across civilizations that eventually disappear.

The full design is in [docs/design-notes.md](docs/design-notes.md).

## Technology

- **Godot 4.7** for the game, visuals and UI. The extension is built against the Godot 4.5 API, so it also loads in newer 4.x editors.
- **C++ simulation core** loaded as a Godot GDExtension (built with [godot-cpp](https://github.com/godotengine/godot-cpp) and SCons). The simulation is a rules-based climate model: believable and explainable, not real fluid physics.
- **Windows first.** Releases will be distributed through GitHub Releases, and the game will offer to update itself.

How the code is organized is covered in [docs/architecture.md](docs/architecture.md).

## Playing

Double-click **Societas.exe** in the repository root. If the game is not on the machine yet it downloads the latest release once into `runtime/` (about 90 MB) and starts it; after that it starts at once. If you built the game yourself with `tools/export-playtest.ps1`, it uses `build/playtest/` instead. Maintainers publish a release by running `tools/package-release.ps1` and uploading `build/Societas-windows.zip` to a GitHub release under that exact name. The launcher is a small Go program in `tools/launcher/`; `tools/build-launcher.ps1` rebuilds `Societas.exe`.

## Building from source

You need:

- [Godot 4.7](https://godotengine.org/download) (standard build, not .NET)
- Python 3 and [SCons](https://scons.org/) (`pip install scons`)
- A C++17 compiler: MinGW-w64 (for example via [MSYS2](https://www.msys2.org/) UCRT64)
- [Git LFS](https://git-lfs.com/)

```sh
git clone --recurse-submodules https://github.com/AeroVega/societas.git
cd societas
git lfs install

# Build the simulation extension into game/bin/
scons platform=windows use_mingw=yes

# Optional: run the native simulation tests (from the repository root: some read files)
scons tests platform=windows use_mingw=yes
build/sim_tests
```

If you cloned without `--recurse-submodules`, run `git submodule update --init`.

Then open `game/project.godot` in Godot and run the project, or use the one-command launch below.

## Running the demo

```powershell
tools/run-demo.ps1
```

It builds the extension if needed and opens the game. Godot is found through the `GODOT` environment variable (point it at `Godot_v4.7.2-stable_win64_console.exe`), then the standard install folder, then the PATH.

For a standalone copy to play outside the repo, `tools/export-playtest.ps1` writes `build/playtest/Societas.exe` with its `.pck` and the simulation DLL. Keep the folder's files together. It needs no Godot export templates.

The game opens on a title screen; its bottom-left corner names the build's commit. **New game** picks a start (a seed, a template or a blank slate) and one preset on each of six axes (size, day length, tilt, orbit, year length, oceans), each labelled by difficulty; **Earth-like** resets them all. In play: drag to spin, scroll to zoom, click a cell to see its climate and why. Keys `1` to `8` switch views (True colour, temperature, rainfall, biomes, winds, ice, ocean currents, hardships), `Tab` shows or hides the column of mini maps (click a map to put its layer on the globe), `Shift+S`, `Shift+M` and `Shift+C` hide or show the sun, the moon and the clouds, `Space` pauses, `+` and `−` change speed from 1 hour to 1 million years per second, `R`, `M`, `T` and `D` pick the sculpt, smooth, roughen and drag brushes (drag moves continents). With a brush on, left-drag applies it and right-drag its opposite (raise and lower, smooth and roughen), middle-drag moves the camera, `Shift`-scroll sizes the brush and `Ctrl`-scroll sets its strength (`[` and `]` size it too). `C`, `V` and `O` pick an act (an icy comet, a volcanic age, the moon-forming impact) to place with a click, `Ctrl+Z` and `Ctrl+Y` undo and redo, `Esc` opens the menu (save, load, options, quit to title; Options holds the Graphics quality and "Count Earth years, not the planet's"), `F5` and `F9` quicksave and quickload, `F3` toggles developer mode, and `H` shows every control. Saves go to named slots in `user://saves/`, and an autosave runs every few minutes. When the first warning sign of a runaway appears, and before a setting change or an act on a calm planet, the game saves a **Last safe point**; the alarm pauses the game and offers to revert to it (also in the menu).

Ease, Steadiness and Time update as you shape the world. Open **Hardships** to put one of the nine surveys on the globe and turn to its cause. A completed edit leaves the earlier scores on their scales and colours places where hardship rose or fell.

**Begin the age of life…** at the top of the left panel (its five icon tabs hold the planet's controls) lists everything that will lock and what your world hands the story; confirming saves **Before the age of life** (the menu loads it back) and plays the eon film (Space pauses, Esc skips, the timeline jumps). In Part 2: `R` picks rain and `C` clear skies (point at the land to read what it would do, click to pay), `W` moves a river (point at land beside a river: the preview shows its new course and the bed that would dry), `E` raises or lowers the ground (`X` flips it, `[` and `]` set its depth), `T` lays bare salt where the planet holds it, `L` opens the chronicles (the people's voices, by place), `F` fast-forwards to the next event, `+` and `−` change speed from a second to 30 years a second (the slow speeds count the planet's own days, or Earth's with the Options row "Count Earth years, not the planet's"; a season and up count the planet's years), `G` switches between the planet and the homeland close up (drag turns, middle-drag moves, scroll comes closer), and `Y` opens the planet's history: the eons, then a record of each crisis and each thing you did, from cause to consequence. Part 2 has no side panel: a chip per people (click one for its card), alert counts under the time bar (click to look at the next), and the tools at the bottom; rest the pointer on a village, route, mark or town badge for details. Amber badges show a warning and red badges show hunger. Their icons show the cause. Use Tab and Enter to read a badge or choose an alert in the time bar. Warnings and crises leave the camera and clock where you set them. The bell controls whether other events stop time. A war's beginning gets a short notice; the red ring on the land shows what it is fought over.

Useful tools include `tools/ci.ps1` (local checks and PR CI), `tools/smoke-test.ps1`, `tools/benchmark.ps1`, `tools/screenshots.ps1` and `tools/review-kit.ps1`. Scenario walkthroughs are in `tools/`; `tools/make_templates.py` rebuilds planet templates (see `tools/requirements.txt`).

## Documentation

- [ROADMAP.md](ROADMAP.md): long-term direction
- [docs/design-notes.md](docs/design-notes.md): product design and open questions
- [docs/architecture.md](docs/architecture.md): code layout and conventions
- [docs/technical-design.md](docs/technical-design.md): simulation specification
- [docs/README.md](docs/README.md): current documentation and the sprint reports

## License

[MIT](LICENSE)
