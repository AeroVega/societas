# Societas

An explorable alternate-history simulator. Shape a planet, let its world and its civilizations evolve, then go anywhere in it, from orbit down to a village street, and find out what emerged and why.

> **Status: pre-alpha, changing direction.** Since January 1, 2027 Societas is something to explore, not a game to manage ([the vision](docs/vision.md)). Development continues on `main`; the earlier game is preserved on `archive/game-era`. The earlier design, with its Mana, Acumen, powers and challenges, is switched off but still there: **Options > Management layer (retired)** brings it back.

## What it is

- **A whole planet.** Oceans, climate, rivers, plants and animals, and every village on it, in one continuous zoom.
- **Geography and geology shape history deeply, but not alone.** Cultures, institutions, particular people and chance matter beside them, and no history is decided in advance.
- **A planet you make.** Hot, cold or Earth-like, with control over its land, oceans, air, orbit, spin and moon.
- **Time from eons to seasons.** Geological ages pass while you build, and centuries of history when people live there.
- **Rare wonders.** A few worlds have giants or countries like no other. Nobody tells you where.

## How it works

1. **Make a world.** Shape it for as long as you like, or begin with the ready-made one. The globe shows what each change does to the climate and to the people who will live there.
2. **The age of life.** One continuous film through your planet's natural history, from first life in the sea to its first people. Pause it or skip it.
3. **Chronicles.** The people are named and their history begins. They live from what the land gives, settle, divide into peoples, trade, quarrel, learn and forget. Nothing is asked of you.

**Finding your way.** **Planet**, **Region** and **Place** in the bar take the view to three heights, and the wheel goes anywhere between. **World** tells what shaped this world and why, which places are worth a visit and what makes each of them so, and who its peoples are. Each entry leads to where it happened. Click a settlement to read what happened there, who it trades with and how its people live; click a road, a river or open land to read that. **The record** (`F2`) holds everything that happened and what each thing grew from.

**Letting time run.** From a second to a year each second, or 10, 30 or 100 years at once with **Jump**, which then tells what changed. Where you look never changes what happens: the same world has the same history.

**Sandbox.** Chosen when the people are named, it is for experiments: bring rain or drought, move a river, raise a range or change what the land holds, and see what follows. Everything in it is free.

What a person should be able to change once people have arrived is [an open question](docs/sprints/simulation-first.md#what-may-be-changed-after-the-age-of-life).

## Technology

- **Godot 4.8** for the game, visuals and UI. The extension is built against the Godot 4.5 API, so it also loads in newer 4.x editors.
- **C++ simulation core** loaded as a Godot GDExtension (built with [godot-cpp](https://github.com/godotengine/godot-cpp) and SCons). The simulation is a rules-based climate model: believable and explainable, not real fluid physics.
- **Windows first.** Releases will be distributed through GitHub Releases, and the game will offer to update itself.

How the code is organized is covered in [docs/architecture.md](docs/architecture.md).

## Playing

Double-click **Societas.exe** in the repository root. If the game is not on the machine yet it downloads the latest release once into `runtime/` (about 90 MB) and starts it; after that it starts at once. If you built the game yourself with `tools/export-playtest.ps1`, it uses `build/playtest/` instead. Maintainers publish a release by running `tools/package-release.ps1` and uploading `build/Societas-windows.zip` to a GitHub release under that exact name. The launcher is a small Go program in `tools/launcher/`; `tools/build-launcher.ps1` rebuilds `Societas.exe`.

## Building from source

You need:

- [Godot 4.8](https://godotengine.org/download) (standard build, not .NET)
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

It builds the extension if needed and opens the game. Godot is found through the `GODOT` environment variable (point it at `Godot_v4.8-stable_win64_console.exe`), then the standard install folder, then the PATH.

For a standalone copy to play outside the repo, `tools/export-playtest.ps1` writes `build/playtest/Societas.exe` with its `.pck` and the simulation DLL. Keep the folder's files together. It needs no Godot export templates.

The game opens on a title screen in the young system your planet will form in; its bottom-left corner names the build's commit. **New Game** picks a start (a seed, a template or a blank slate) and one preset on each of six axes (size, day length, tilt, orbit, year length, oceans), each labelled by difficulty; **Earth-like** resets them all. **Create planet** shows that planet forming, about 40 seconds that `Esc` skips and **Options > Planet formation** turns off ([the opening](docs/opening.md)). In play the controls follow strategy games, and **Options > Controls** rebinds any key, offers a second layout (RTS: `WASD` moves the view and the screen's edge pans) and resets them; the help (`F1` or `H`) is written from the current keys. The default layout is mouse-led: left-drag moves the view, right- or middle-drag turns it (and, low over the land, tilts it), the wheel zooms toward the point under the pointer in one continuous motion from the whole planet down toward the ground (the camera tilts toward the horizon as it comes down), a click before the age of life inspects the local climate and its causes, a double-click centres the view there, and a right-click or `Esc` puts a tool down. The arrow keys move the view, `Q` and `E` turn it, `Ctrl` with the up and down arrows tilts it, and `Page Up` and `Page Down` zoom. `Space` pauses, `+` and `−` change speed from 1 hour to 1 million years per second. The number keys are tool slots in both parts; before the age of life they pick from the toolbox page that is open. `Shift` and a number key picks a view (True colour, temperature, rainfall, biomes, winds, ice, ocean currents, hardships, plates), `V` and `Shift+V` step through them, `F6` opens **Map layers** (before the age of life each layer is a small map; click one to put it on the globe), `Shift+S`, `Shift+M` and `Shift+C` hide or show the sun, the moon and the clouds, and `N` turns the day-night shading on or off. `Ctrl+Z` and `Ctrl+Y` undo and redo, `Esc` (after putting the tool down and closing a panel) opens the menu (save, load, options, quit to title; Options holds the Graphics quality, "Count Earth years, not the planet's" and the controls), `F5` and `F9` quicksave and quickload, `F10` hides the interface, and `F11` reports a problem: it saves the picture, the exact view, the world and what just happened in one folder, and copies the folder's path. `Ctrl+F11` copies the view alone as a line of text, and `F7` opens developer mode's panel ([playtest instruments](docs/development-guide.md#playtest-instruments)). **Options > Reduce flashes** softens impacts, lightning and fast seasons. Saves go to named slots in `user://saves/`, and an autosave runs every few minutes. When the first warning sign of a runaway appears, and before a setting change or an act on a calm planet, the game saves a **Last safe point**; the alarm pauses the game and offers to revert to it (also in the menu). Reverting leaves time stopped.

Ease, Steadiness and Time update as you shape the world. Open **What will be hard** to put one of the nine surveys on the globe and turn to its cause. A completed edit leaves the earlier scores on their scales and colours places where hardship rose or fell.

Before the age of life the workspace is a toolbox of nine pages. `Ctrl` and `1` to `7` open the first seven, and the links above the tools open the last two. The number keys pick from the tools the open page lists, in order. Everything there is free, and the last 50 acts can be undone. An act that touches the whole planet (an impact, a volcano, a moon, a volcanic age, or a change to its water or air) is undone by bringing back the world from before it, its age included. The last eight of those worlds are kept.

| Page | What it is for |
|---|---|
| **Planet** | Size, orbit, tilt, day length and presets. |
| **Land** | Raise and lower, smooth, roughen, flatten, move; draw a valley or a ridge; lift a plateau; weather a region or the whole planet. |
| **Water** | Draw a river, sink a basin, cut a strait, raise a land bridge, build a delta. These reshape the ground and move no water. A separate control adds or takes away water for the whole planet. |
| **Climate** | Carbon dioxide and nitrogen; temporary pushes on a region (warmer, cooler, wetter, drier) that fade over a time you set; the ground's own colour; the climate's map layers. |
| **Geology** | Volcanoes, mantle plumes, volcanic ages, and the plates: push, split, weld, raise a range, open a rift, drift. |
| **Riches** | Ore and stone, salt, soil and wild kinds, placed or taken away. They pass into the age of life. |
| **Events** | Impacts (size, speed, angle and what the body is made of, with presets from a small iron to a world-breaker) and the making of a moon. |
| **What will be hard** | The nine hardship surveys. |
| **What this world remembers** | The planet's history: impacts, volcanoes, seas and rivers, each with a way back to its place. |

A tool in hand shows its mark on the ground and says at the pointer what it will do there. With a brush, left-drag applies it, right-drag does its opposite and holding still keeps building. Paths are drawn freehand. `Shift`-scroll sets a tool's size, `Ctrl`-scroll its strength, `X` flips it and `Esc` puts it down. Tools keep their real size at every zoom: a hill raised beside a valley and a continent raised from orbit are the same kind of edit.

Rivers and lakes follow the land a moment after an edit; the toolbox says while they catch up. The climate answers as time runs. The **Raise a range** and **Open a rift** tools set plates moving, so run geological time to see the mountains or the new sea.

**The age of life** is one continuous film through what became of your planet, chapter by chapter. Each chapter is held long enough to read why it happened and to look at the land, then the film goes on. `Space` pauses, `+` and `−` change its pace and `Esc` skips to the first people; while paused, `Esc` opens the menu. While a chapter is held, click an earlier one on the line at the foot of the screen to see it again ([the age of life](docs/age-of-life.md)).

Before the first camps are named, up to three things may still go one way or another. **A refuge** comes up when the land near the camps can support another wild lineage. Pick one to shelter, or press `Space` to leave it alone. Going straight to the first people also passes up these choices. To try another outcome, load **Before the age of life**. Look for the result in **Crops and herds** (`Alt+0`).

**The last migration** lets you open or close a passage. The nearest wild herd can range farther or lose ground. The ring shows its reach. Only suitable habitat inside it can support the herd. Press `Space` to leave it alone.

**The great glaciation** comes up before the last migration when a shallow shelf can connect two shores and a wild herd can survive on the far side. Help it cross or leave it alone. After the thaw, the herd can remain in its new habitat. The ring marks its destination.

The whole game is played through one bar and one workspace. The bar holds the mode, **Map layers**, time and the ways in; the workspace on the right follows what you select, and Back (`Esc`, the link above the title, or the mouse's back button) returns to the page and the view before. Before the age of life it holds the toolbox described above. **Begin the age of life…** in the bar lists everything that will lock; confirming saves **Before the age of life** (the menu loads it back) and begins the journey described above.

Once people live there: `F2` (or `Y`) opens the record, `F3` (or `L`) the chronicles (the people's voices, by place) and `F8` (or `K`) the ledger of peoples, settlements, trade, capabilities and the timeline. `Alt` with a number selects one of ten society map views (`Alt+0` is the tenth, **Crops and herds**). `F` fast-forwards to the next event, `+` and `−` change speed (the slow speeds count the planet's own days, or Earth's with the Options row "Count Earth years, not the planet's"). `G` flies down to the land or back out to the planet, `Home` flies to the homeland, and `R` renames what the pointer is on. Double-click a settlement to fly to its streets. The bell beside the time controls lets you choose which events pause time.

In **Sandbox** the number keys hold its tools: `1` shapes the land (`X` raises or lowers it, `[` and `]` or `Ctrl`-scroll set its depth), `2` lays bare salt, `3` eases a stirring volcano or fault, `4` moves a river, `5` and `6` are rain and clear skies, and `7` to `9` the climate tools. `Ctrl+1` to `Ctrl+9` hold those of a larger scale: a wet, dry, warm or cold decade, a great spring, a mountain pass, plague or blight, and letting a wild plant or herd cross a barrier. Each shows what it would do before it does it.

With the management layer on, Chronicles has the earlier design: Mana and Acumen pay for powers, `F4` (or `B`) carries the Flame, and jumps are earned. [The design notes](docs/design-notes.md) and the [creative review](docs/creative-direction.md) describe it.

Useful tools include `tools/ci.ps1` (local checks and PR CI), `tools/smoke-test.ps1`, `tools/benchmark.ps1`, `tools/screenshots.ps1` and `tools/review-kit.ps1`. `tools/make_templates.py` rebuilds planet templates (see `tools/requirements.txt`).

## Documentation

- [docs/vision.md](docs/vision.md): what Societas is, and what it is not
- [docs/sprints/simulation-first.md](docs/sprints/simulation-first.md): what stays, retires and is rebuilt, and the next pull requests
- [ROADMAP.md](ROADMAP.md): what is still to be built
- [docs/design-notes.md](docs/design-notes.md): how the world and its peoples were designed
- [docs/age-of-life.md](docs/age-of-life.md): the journey from the finished planet to its first people
- [docs/architecture.md](docs/architecture.md): code layout and conventions
- [docs/technical-design.md](docs/technical-design.md): current code map and durable technical boundaries
- [docs/README.md](docs/README.md): documentation index and active forward-looking plans

## License

Societas is source-available under the [Societas Community License](LICENSE).
You may study, build, modify, and share the covered game material for
noncommercial purposes, subject to its notice requirements. Commercial
redistribution requires prior written permission from the applicable rights
holders. The license does not restrict private use or private modification.
It is not an OSI-approved open-source license.

Earlier MIT-licensed material retains its existing permissions; see
[the historical MIT notice](LICENSE-MIT-LEGACY). Third-party components
and separately licensed assets retain their own terms. This change is
prospective and cannot withdraw previously granted rights.
