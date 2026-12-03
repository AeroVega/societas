# Societas

A real-time god game on a planetary scale. Start with a lifeless rock, shape its oceans, orbit and continents, and watch life, culture and civilization grow out of the world you built, in the spirit of *Guns, Germs, and Steel*.

> **Status: pre-alpha.** The repository currently holds the project skeleton and a placeholder simulation. There is nothing to play yet. Follow progress in the [roadmap](ROADMAP.md).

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

# Optional: run the native simulation tests
scons tests platform=windows use_mingw=yes
build/sim_tests
```

If you cloned without `--recurse-submodules`, run `git submodule update --init`.

Then open `game/project.godot` in Godot and run the project. For now it prints a greeting from the C++ core and quits.

## Documentation

- [ROADMAP.md](ROADMAP.md): long-term milestones
- [docs/design-notes.md](docs/design-notes.md): design, pillars and open questions
- [docs/architecture.md](docs/architecture.md): repository layout and conventions
- [docs/technical-design.md](docs/technical-design.md): planet grid, simulation model and technical decisions

## License

[MIT](LICENSE)
