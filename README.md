# Societas

A real-time god game on a planetary scale. Start with a lifeless rock, shape its oceans, orbit and continents, and watch life, culture and civilization grow out of the world you built, in the spirit of *Guns, Germs, and Steel*.

> **Status: pre-alpha.** Milestone 1 is nearly done: a game you can start from a title screen, on a planet you pick by presets, then sculpt and retune while a rules-based climate and a carbonate-silicate thermostat respond, up to a million years per second. A first slice of milestone 3 shows the odds of life forming as you tune the planet, and marks the moment the first cells appear. Sprint 3 made the planet feel alive (a sun, clouds on the winds, ocean currents, seasons at every speed), added a column of mini maps, animated the interface, and gave the player acts at planetary scale (comets, volcanic ages, a moon-forming impact) and a way to lose: a runaway greenhouse or a runaway freeze. Sprint 4 made the simulation visible on the planet itself: eruption columns, lava and ash drifting on the real winds, a hazier, dimmer sky while a volcanic age lasts, comets you watch strike, steam over warming seas, clouds in the storm tracks, an ocean currents layer, and a new brush mode. Follow progress in the [roadmap](ROADMAP.md) and the sprint reports ([sprint 1](docs/sprints/01-vertical-slice/REPORT.md), [sprint 2](docs/sprints/02-planet-you-can-shape/REPORT.md), [sprint 3](docs/sprints/03-living-planet/REPORT.md), [sprint 4](docs/sprints/04-visible-planet/REPORT.md)).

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

1. **Barren rock:** shape oceans, sun distance and planetary makeup.
2. **First life:** get life to appear at all.
3. **Multicellular life:** tune the climate so evolution can proceed.
4. **Early intelligence:** keep the climate stable enough for a thinking species to emerge.
5. **Society and onward:** civilizations rise, and geography decides who leads.

It is one continuous game. Fast-forward carries you between milestones, and later starting points unlock as you play.

Between interventions you play detective: zoom into regions, read the **living chronicles** (the voices of individual people, which hint at what the geography is doing to them), and catch problems early, before a quiet volcano becomes an emergency. A shared scoreboard rewards a society that does well for everyone: population, the prosperity of its poorest people, and happiness.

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

The game opens on a title screen. **New game** picks a start (a seed, a template or a blank slate) and one preset on each of six axes (size, day length, tilt, orbit, year length, oceans), each labelled by difficulty; **Earth-like** resets them all. In play: drag to spin, scroll to zoom, click a cell to see its climate and why. Keys `1` to `8` switch views (True colour, temperature, rainfall, biomes, winds, ice, cradles of life, ocean currents), `Tab` shows or hides the column of mini maps (click a map to put its layer on the globe), `Shift+S`, `Shift+M` and `Shift+C` hide or show the sun, the moon and the clouds, `Space` pauses, `+` and `−` change speed from 1 hour to 1 million years per second, `R`, `M`, `T` and `D` pick the sculpt, smooth, roughen and drag brushes (drag moves continents). With a brush on, left-drag applies it and right-drag its opposite (raise and lower, smooth and roughen), middle-drag moves the camera, `Shift`-scroll sizes the brush and `Ctrl`-scroll sets its strength (`[` and `]` size it too). `C`, `V` and `O` pick an act (an icy comet, a volcanic age, the moon-forming impact) to place with a click, `Ctrl+Z` and `Ctrl+Y` undo and redo, `Esc` opens the menu (save, load, options, quit to title), `F5` and `F9` quicksave and quickload, `F3` toggles developer mode, and `H` shows every control. Saves go to named slots in `user://saves/`, and an autosave runs every few minutes. When the first warning sign of a runaway appears, and before a setting change or an act on a calm planet, the game saves a **Last safe point**; the alarm pauses the game and offers to revert to it (also in the menu).

Other scripts: `tools/smoke-test.ps1` (headless check of the extension and a scripted walk through the play scene), `tools/benchmark.ps1` (frame rate at 2560 × 1440), `tools/screenshots.ps1`, `tools/review-kit.ps1` (renders the templates and default seed in every view for review), `tools/make_templates.py` (planet templates; needs `pip install -r tools/requirements.txt`).

## Documentation

- [ROADMAP.md](ROADMAP.md): long-term milestones
- [docs/design-notes.md](docs/design-notes.md): design, pillars and open questions
- [docs/architecture.md](docs/architecture.md): repository layout and conventions
- [docs/technical-design.md](docs/technical-design.md): planet grid, simulation model and technical decisions
- [docs/README.md](docs/README.md): where each kind of doc lives, and every sprint's prompt, plan and report

## License

[MIT](LICENSE)
