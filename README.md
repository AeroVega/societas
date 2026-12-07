# Societas

A real-time god game on a planetary scale. Start with a lifeless rock, shape its oceans, orbit and continents, and watch life, culture and civilization grow out of the world you built, in the spirit of *Guns, Germs, and Steel*.

> **Status: pre-alpha.** Milestone 1 is nearly done: a game you can start from a title screen, on a planet you pick by presets, then sculpt and retune while a rules-based climate and a carbonate-silicate thermostat respond, up to a million years per second. A first slice of milestone 3 shows the odds of life forming as you tune the planet, and marks the moment the first cells appear. Sprint 3 made the planet feel alive (a sun, clouds on the winds, ocean currents, seasons at every speed), added a column of mini maps, animated the interface, and gave the player acts at planetary scale (comets, volcanic ages, a moon-forming impact) and a way to lose: a runaway greenhouse or a runaway freeze. Sprint 4 made the simulation visible on the planet itself: eruption columns, lava and ash drifting on the real winds, a hazier, dimmer sky while a volcanic age lasts, comets you watch strike, steam over warming seas, clouds in the storm tracks, an ocean currents layer, and a new brush mode. Sprint 5 prototyped the game's two parts: commit the world you built, watch a film of the billions of years until the first tool-using species appears where your world made it likely, name it, see its homeland close up, and watch, or pay mana for rain that can bring its first harvest. Sprint 6 made Part 2 a loop that repeats: a people of bands and then villages lives off the land and its rivers, the year's weather tests them, the game warns of a lean year before it lands and stops time for it, and you answer only through the weather (rain, or holding the rain back), with a record of what each answer did and mana earned from their history. Sprint 7 lets geography split the species into peoples: groups set apart by mountains, desert, sea or distance become peoples of their own, living as their land lets them (farming a river plain, herding dry grass, fishing a coast); peoples that meet trade food and salt or raid each other, and you can read their troubles in their own voices, move a river (its consequences come due later), and see your acts live on as their stories. Sprint 8 makes one story outlast its telling: a people that lived through a deadly flood rebuilds above the flood line on its own, and the old village site stays on the riverbank, where a player can still find it centuries later and trace it back to the flood and what caused it. Sprint 9 gives Part 2 its own interface, with no side panel: a chip per people, the peoples' lands and routes' traffic on the map, a people that parts only after lost contact and a different way of life, and a war over shared land. Sprint 10 makes the land readable close up (relief, contours, cover, fields and herds), adds a land brush that raises or cuts a district, and lets the player lay bare salt where a dry hollow holds it. Sprint 11 adds six traded goods, villages that specialize when trade is reliable, and seafaring between known settlements, which storms can close. Sprint 12 hardens the Part 2 world: the planet is frozen at the commit, reshaped land changes rain, Part 2 counts the planet's own years (with an Earth-years option), food follows the biome, each tool has its reach, and the game renders with Vulkan and offers Low, Medium and High graphics. Follow progress in the [roadmap](ROADMAP.md) and the sprint reports ([sprint 1](docs/sprints/01-vertical-slice/REPORT.md), [sprint 2](docs/sprints/02-planet-you-can-shape/REPORT.md), [sprint 3](docs/sprints/03-living-planet/REPORT.md), [sprint 4](docs/sprints/04-visible-planet/REPORT.md), [sprint 5](docs/sprints/05-worldbuilding-to-intelligent-life/REPORT.md), [sprint 6](docs/sprints/06-first-society-loop/REPORT.md), [sprint 7](docs/sprints/07-peoples-apart/REPORT.md), [sprint 8](docs/sprints/08-world-remembers/REPORT.md), [sprint 9](docs/sprints/09-peoples-in-motion/REPORT.md), [sprint 10](docs/sprints/10-a-bigger-hand/REPORT.md), [sprint 11](docs/sprints/11-the-trade-overhaul/REPORT.md), [sprint 12](docs/sprints/12-hardening/REPORT.md)).

![The default planet in True colour, 600,000 years after its orbit was nudged outward](docs/sprints/02-planet-you-can-shape/screen_geological_time.png)

## What it is

- **Geography drives everything.** The shape of continents, oceans and climate decides how life evolves, how easily a society progresses, how its culture forms and which cultures come to dominate.
- **You shape the stage, never the actors.** Every power you have works through the physical world. A mountain range is a migration barrier early on, a copper source later, and a coal field after that. You never place an ideology.
- **A fully customizable planet.** Hot, cold or Earth-like, with control over oceans, distance from the sun and orbit.
- **Real time, from eons to years.** Time speeds up through geological ages and slows once civilizations appear. Your powers scale with it: continents move in the eons, a river's course in the millennia, a harvest in the centuries.
- **Zoom from sandbox to surgical.** Stay zoomed out and hands-off, or make precise tweaks to one region to nudge the story.
- **An invisible god.** Your actions leave fingerprints on culture, so a flood you cause can become a sacred myth, but nobody ever learns you exist.

## How it plays

You set the planet up, press play, lean back and watch, and step in when something big happens or when you choose to make it happen.

The game has two parts:

1. **Part 1, worldbuilding:** shape the oceans, the orbit, the spin, the star, the moon and the land, for as long as you like, with the live odds of first life as your guide.
2. **The eons:** when you commit, the planet locks and billions of years pass as a film: first life, oxygen filling the air, life coming ashore and greening the land, until the first species that makes tools appears.
3. **Part 2, intelligent life:** name the species, see how your world shaped it, and watch its people live off the land: they gather, learn to sow, grow, crowd, go hungry and move. The game warns you when a dry year, a flood, a cold year or crowding is coming, and you may answer through the weather, or by moving a river, with mana their history earns. Geography sets groups apart into peoples who trade or raid when they meet. Societies rise from there, and geography decides who leads (to come).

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

The game opens on a title screen; its bottom-left corner names the build's commit. **New game** picks a start (a seed, a template or a blank slate) and one preset on each of six axes (size, day length, tilt, orbit, year length, oceans), each labelled by difficulty; **Earth-like** resets them all. In play: drag to spin, scroll to zoom, click a cell to see its climate and why. Keys `1` to `8` switch views (True colour, temperature, rainfall, biomes, winds, ice, cradles of life, ocean currents), `Tab` shows or hides the column of mini maps (click a map to put its layer on the globe), `Shift+S`, `Shift+M` and `Shift+C` hide or show the sun, the moon and the clouds, `Space` pauses, `+` and `−` change speed from 1 hour to 1 million years per second, `R`, `M`, `T` and `D` pick the sculpt, smooth, roughen and drag brushes (drag moves continents). With a brush on, left-drag applies it and right-drag its opposite (raise and lower, smooth and roughen), middle-drag moves the camera, `Shift`-scroll sizes the brush and `Ctrl`-scroll sets its strength (`[` and `]` size it too). `C`, `V` and `O` pick an act (an icy comet, a volcanic age, the moon-forming impact) to place with a click, `Ctrl+Z` and `Ctrl+Y` undo and redo, `Esc` opens the menu (save, load, options, quit to title; Options holds the Graphics quality and "Count Earth years, not the planet's"), `F5` and `F9` quicksave and quickload, `F3` toggles developer mode, and `H` shows every control. Saves go to named slots in `user://saves/`, and an autosave runs every few minutes. When the first warning sign of a runaway appears, and before a setting change or an act on a calm planet, the game saves a **Last safe point**; the alarm pauses the game and offers to revert to it (also in the menu).

**Begin the age of life…** at the top of the left panel (its five icon tabs hold the planet's controls) lists everything that will lock and what your world hands the story; confirming saves **Before the age of life** (the menu loads it back) and plays the eon film (Space pauses, Esc skips, the timeline jumps). In Part 2: `R` picks rain and `C` clear skies (point at the land to read what it would do, click to pay), `W` moves a river (point at land beside a river: the preview shows its new course and the bed that would dry), `L` opens the chronicles (the people's voices, by place), `F` fast-forwards to the next event, `+` and `−` change speed from a second to 30 years a second (a season and up count the planet's own years; a week and below are real time), `G` switches between the planet and the homeland close up (drag turns, middle-drag moves, scroll comes closer), and `Y` opens the planet's history: the eons, then a record of each crisis and each thing you did, from cause to consequence. Part 2 has no side panel: a chip per people (click one for its card), alert counts under the time bar (click to look at the next), and the tools at the bottom; rest the pointer on a village, route, mark or ring to see what it is. The game stops time for a warning or a crisis, turns the view to it and pins it; the bell in the time bar sets how often. A war's beginning gets a short notice; the red ring on the land shows what it is fought over.

Other scripts: `tools/ci.ps1` (standardized local/CI check: repo hygiene, extension and test builds, native tests, `_GLIBCXX_ASSERTIONS` bounds-checked tests, headless Godot smoke and flow tests, and Go launcher tests; run automatically on PRs via `.github/workflows/ci.yml`), `tools/smoke-test.ps1` (headless check of the extension and a scripted walk through the play scene), `tools/benchmark.ps1` (frame rate at 2560 × 1440, Part 1 and Part 2), `tools/screenshots.ps1`, `tools/review-kit.ps1` (renders the templates and default seed in every view for review), `tools/world-remembers.ps1` (sprint 8's walkthrough: writes its starting save and opens it, or captures it with `-Shots <dir>`), `tools/peoples-in-motion.ps1` (sprint 9), `tools/a-bigger-hand.ps1` (sprint 10) and `tools/the-trade-overhaul.ps1` (sprint 11), which open their walkthroughs the same way, `tools/make_templates.py` (planet templates; needs `pip install -r tools/requirements.txt`).

## Documentation

- [ROADMAP.md](ROADMAP.md): long-term milestones
- [docs/design-notes.md](docs/design-notes.md): design, pillars and open questions
- [docs/architecture.md](docs/architecture.md): repository layout and conventions
- [docs/technical-design.md](docs/technical-design.md): planet grid, simulation model and technical decisions
- [docs/README.md](docs/README.md): where each kind of doc lives, and every sprint's prompt, plan and report

## License

[MIT](LICENSE)
