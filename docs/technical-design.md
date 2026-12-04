# Societas technical design

Dec 3, 2026

This document records the technical decisions behind the simulation and its link to Godot. [design-notes.md](design-notes.md) holds the game vision and stays the source for *what* the game is; this document covers *how* it is built. [architecture.md](architecture.md) covers repository layout.

Each entry has a status:

- **Decided:** chosen by the project owner.
- **Proposed:** a recommendation awaiting review. Treat it as the working plan until changed.
- **Open:** not yet decided. Do not build on it without settling it first.

## 1. Goals and constraints

- The simulation is the heart of the game. Its value comes from detail, and its surprises must be explainable (design notes, "Simulation model").
- The player-visible planet is a sphere. Climate, and later life and society, are computed on it.
- The sim must scale from a barren rock to a full civilization on one planet, with each layer ticking at its own pace.
- Windows first, single executable plus a small native library.
- **Built for the author's machine first: Decided.** The reference hardware is an AMD Ryzen 7 7800X3D (8 cores, 16 threads, 96 MB L3 cache), an AMD Radeon RX 9070 XT and 32 GB of DDR5 RAM. Other hardware is not a design target for now.
- **Frame rate: Decided.** The game holds a stable 60 fps minimum on the reference hardware, judged by 1% lows (the slowest frames), not the average. Frame time stays at or under 16.7 ms.
- **Display: Decided.** The author's monitor is 2560 × 1440 at up to 240 Hz, with 10-bit colour and HDR. Frame rate is tested at 2560 × 1440. The 60 fps minimum is the requirement. Smoother camera and UI at higher refresh rates is a stretch goal, helped by the simulation running independently of the frame rate.
- The author is the only developer and plays the game, with Claude Code doing most of the implementation. Structure must therefore be checkable by automated tests, since there is no large team to catch mistakes by eye.

## 2. Planet representation

### 2.1 Hex-sphere: **Decided**

The planet is a **hexagonal geodesic grid**: a subdivided icosahedron projected onto the sphere, with each vertex becoming a cell. Almost all cells are hexagons, and exactly 12 are pentagons.

Why this over the alternatives:

- **Latitude/longitude grid:** cells pinch together at the poles, so the poles would need special handling in a game where polar ice and albedo matter.
- **Cube-sphere:** workable and easy to texture, but cells stretch near the cube's corners and edges, and neighbor relations are less uniform.
- **Hex-sphere:** cell area and shape vary little across the globe, and every cell has neighbors at nearly equal distance. That suits spreading processes (wind, heat, moisture, ocean currents, migration, trade) and means no part of the planet is simulated at a different effective resolution.

Costs accepted with this choice:

- No `[x][y]` indexing. Neighbors come from a precomputed table.
- The 12 pentagon cells have 5 neighbors, not 6, and every algorithm must handle that without special cases in the layers above the grid (see 2.3).
- Mapping the grid to textures and meshes for rendering takes more work than a cube-sphere.

### 2.2 Resolution levels: **Proposed**

A grid at subdivision frequency *n* has `10 n² + 2` cells (12 pentagons, the rest hexagons). Sizes assume an Earth-like radius of 6,371 km; the planet radius is a game parameter, so cell sizes scale with it.

| Level | Frequency *n* | Cells | Avg. cell area | Approx. cell width |
| --- | --- | --- | --- | --- |
| 6 | 64 | 40,962 | ~12,450 km² | ~110 km |
| 7 | 128 | 163,842 | ~3,110 km² | ~55 km |
| 8 | 256 | 655,362 | ~780 km² | ~28 km |
| 9 | 512 | 2,621,442 | ~195 km² | ~14 km |

Working plan:

- Levels double *n* each step, so a coarse cell relates cleanly to the finer cells inside its footprint.
- **Level follows planet size (see 2.5).** Cell area scales with the planet's surface area, so one fixed level would give 15 km cells on a Mars-sized planet and 70 km cells on a 2.5x super-Earth. Instead each planet picks the smallest level whose average cell width is about 30 to 35 km, which gives level 7 for a Mars-sized planet, level 8 for Earth, and level 9 at 2.5x Earth.
- **Level 8 is the cap until measurement says otherwise.** An Earth-sized planet at level 8 is the first-slice target. Level-8 per-cell fields are about 2.6 MB each as 32-bit floats, so a couple dozen fit in the 7800X3D's 96 MB cache, which is a reason to keep layers as flat arrays. Level 9 is about 10.5 MB per field and would not fit. Until measured, planets that want level 9 run at level 8 with coarser cells.
- Resolution is a configuration value read once per planet. The sim never hard-codes cell counts.
- Layers may run at different levels: slow, smooth systems (tectonics, ocean currents) at a coarse level, and fast or detailed ones (weather, biomes, later society) at a finer one. Mapping between levels goes through the parent-child relation of the icosahedral subdivision.

### 2.3 Grid interface: **Proposed**

The grid is a self-contained module in the sim core (`sim/core/.../grid/`). Everything above it sees only this interface and never the geometry underneath:

- Cell count and cell ids (dense integers `0..N-1`, so per-cell data lives in flat arrays).
- Per-cell: center position (unit vector), latitude and longitude, area, and the ordered list of neighbor ids (5 or 6).
- Per-neighbor-pair: distance and direction, so spreading algorithms are written once against "neighbors", not "six sides".
- Parent and children lookup between levels.

Why: the grid type then stays swappable, the climate rules never branch on pentagons, and the grid can be tested alone (neighbor symmetry, total area, 12 pentagons, no gaps) before anything depends on it.

### 2.4 Local detail beyond the global grid: **Open**

City-scale zoom may need finer detail than level 8 or 9 provides globally. Options: refine the grid locally around the viewed region, add procedural sub-cell detail at render time, or run societies at a finer level than climate. To be decided before milestone 5 (city-scale zoom); the grid interface above should not rule any of them out.

### 2.5 Planet size: **Decided**

The player sets the planet's radius within fixed bounds:

- **Lower bound:** Mars's radius, 3,389.5 km (0.53 times Earth's).
- **Upper bound:** 2.5 times Earth's radius, 15,927.5 km (a super-Earth).
- **Density:** the same at every size, Earth's 5,513 kg/m³, so surface gravity is predictable: `g = (4/3) π G ρ R`, which grows in direct proportion to radius.

| Planet | Radius | Surface gravity | Surface area | Mass | Escape velocity |
| --- | --- | --- | --- | --- | --- |
| Mars-sized | 3,389.5 km | 5.2 m/s² | 144 million km² | 0.15 Earth | 6.0 km/s |
| Earth | 6,371 km | 9.8 m/s² | 510 million km² | 1.0 Earth | 11.2 km/s |
| 2.5x Earth | 15,927.5 km | 24.5 m/s² | 3,188 million km² | 15.6 Earth | 28.0 km/s |

"Mars-sized" refers to radius only. At Earth's density the planet is denser than real Mars, so its gravity is higher than the real 3.7 m/s².

**Proposed:**

- Gravity, mass and escape velocity are derived in one place in the core from radius and density. No other code computes them.
- The grid is built once on a unit sphere. Cell areas and neighbor distances are scaled by the radius when queried, so one grid serves any planet size.
- Climate rules take gravity as an input. It governs atmosphere retention and scale height, and may later limit mountain height.

**Earth-sized is the tuned size: Decided.** Playtesting and climate tuning focus on an Earth-sized planet until its mechanics are right. Other sizes work by construction (the radius is a parameter everywhere) but are not tuned or performance-checked until later, so they may look rough.

### 2.6 Starting terrain: **Decided**

A new planet starts from one of three sources:

1. **Seeded generation:** a random planet from a seed.
2. **Hand-authored templates:** designed planets shipped with the game.
3. **Blank slate:** a simple, featureless planet for the player to sculpt.

**Proposed:**

- **One output.** All three produce the same thing, a starting elevation for every cell, with ocean level set separately. Everything downstream is identical whatever the source.
- **Blank slate** is a uniform elevation everywhere. Combined with the ocean level setting, it is a bare world or a water world to sculpt from.
- **Templates** are stored as resolution-independent data, such as equirectangular 16-bit heightmaps tracked in Git LFS, and sampled onto the grid at whatever level and radius the planet uses. One template then works at every planet size.
- **Seeded generation** is a deterministic function of the seed and parameters, defined on the sphere by position rather than per cell, so the same seed gives a recognizably similar planet at different resolutions. The generation algorithm is open (see section 8).
- **The first templates are generated by Claude: Decided.** A script in `tools/` builds them from fixed seeds and parameters, so they are reproducible, and the outputs are committed as heightmaps. They come after seeded generation exists. The author reviews each one before it ships.
- **First set: Proposed.** A few archetypes chosen for what they teach about the geography pillar, for example a single supercontinent with a dry interior, an archipelago world, and two continents divided by a wide ocean. Each template has a short description of the lesson it shows.

## 3. Simulation model

### 3.1 Rules-based layers: **Decided**

The climate is a rules-based model (design notes). Real fluid dynamics is out of scope. Layers feed upward: tectonics, land, winds and currents, climate, biomes, life, society. Each layer is its own module.

### 3.2 Per-layer tick rates: **Proposed**

Each layer advances on its own schedule, driven by a shared simulation clock measured in simulated years. The clock's speed is set by the player's time control. At fast speeds, slow layers update on large steps and fast layers are averaged or skipped. At slow speeds, the reverse. A layer declares the time scale it needs, and the scheduler decides when to run it. This is what makes the powers-scale-with-time-speed rule in the design notes fall out of the structure rather than be special-cased.

**Geological time speeds: Decided (2026-12-03).** The barren-rock era runs at speeds up to 1 million years per second, with the climate in yearly-average mode, so the atmosphere answers sun distance through its real geological mechanism. Its rates start from real values and may be shortened for play, with each change logged (design notes, "Science: facts first, then distort").

### 3.3 Determinism and saves: **Proposed**

- The sim is deterministic given a seed and the player's recorded actions. This makes bugs reproducible and tests meaningful.
- Use a seeded generator owned by the sim, never global randomness.
- All sim state is plain data (flat arrays per layer), so a save is a serialization of that state plus the clock and seed. Save format is versioned from day one.
- Avoid floating-point behavior that differs between runs on the same machine (fixed iteration orders, no data races in the core).

### 3.4 Explainability: **Proposed**

Surprising outcomes must be traceable. Each derived value (a cell's temperature, rainfall, biome) should be computable from named contributions (latitude, elevation, currents, rain shadow), so the game can later show "why is it dry here?" without reverse-engineering. Layers should store or be able to recompute those contributions, not only the final value.

### 3.5 Direct terrain editing: **Decided**

The player can raise mountains and carve ocean basins directly. This is geography, so it fits the core pillar.

**Proposed:**

- Elevation per cell is editable through **brush commands** (raise, lower, smooth). An ocean basin is carving elevation below the ocean level, not a separate mechanism.
- Brush size is in kilometres, not cells, so a brush behaves the same at every resolution and planet size.
- Edits go through the command queue (section 4.2) and are recorded with the seed, so a planet can be replayed (3.3).
- After an edit, the layers above it (winds, currents, climate, biomes) recompute from the new terrain. Updating only the affected region first is an optimization to consider, not a requirement.
- **Few limits.** The sandbox stays forgiving, matching the design notes: gravity's cap on relief (below) is the only limit on brushes. Limits tied to time speed come with the later chapters.
- **Gravity limits relief: Decided (2026-12-03).** Terrain can't rise above, or sink below, heights set by surface gravity: about 9 km up and 11 km down on Earth, scaling inversely with gravity. The interface says when a brush hits the limit.
- **Undo and redo: Decided (2026-12-03).** Terrain strokes and parameter changes can be undone and redone, about 50 steps, with Ctrl+Z and Ctrl+Y. The undo history isn't saved.

### 3.6 Orbit and rotation: **Decided**

The player controls these, besides sun distance:

| Parameter | Range | Notes |
| --- | --- | --- |
| Axial tilt | 0° to 180° | At 90° the poles face the star in turn and seasons are extreme. Above 90° the planet spins backward (retrograde), so there is no separate spin-direction setting. |
| Day length | 6 hours (fastest) to tidally locked (slowest) | Tidally locked means the day equals the year, so one hemisphere always faces the star. |
| Eccentricity | 0 (circular) to 1/3 | At 1/3 the planet is twice as far from the star at its farthest as at its nearest, so the sunlight it receives varies fourfold over a year. |

**Proposed:**

- Sun distance and year length follow the star and orbit rules in 3.8.
- Tidal locking is a 1:1 spin-orbit lock only. Other resonances are not modelled.
- The wind rules take rotation rate as an input. An Earth-like day gives the familiar bands of circulation, a 6-hour day gives more and narrower bands, and a tidally locked planet gets a day-side to night-side flow. These are test cases for the climate layer.
- Day-night and seasonal cycles are derived from these three parameters plus sun distance, so layers that need them (climate, later life) get them from one place in the core.

### 3.7 Atmosphere: **Decided**

The atmosphere is derived, never set directly by the player. Four things shape it:

- **Planet size:** gravity and escape velocity decide what the planet can hold (2.5).
- **Sun distance:** heat and the star's radiation decide how much is lost and how strongly it warms the planet.
- **Geological activity:** volcanoes and tectonics add gas, such as carbon dioxide.
- **Biological processes:** life changes the mix, for example by drawing down carbon dioxide and adding oxygen.

This keeps to the core pillar: the player shapes the planet and the sun's position, and the atmosphere follows.

**Proposed:**

- The atmosphere is its own layer with its own state. The greenhouse effect is computed from that state and feeds the climate layer.
- **Three gases: Decided.** Carbon dioxide, oxygen and nitrogen. Methane is deferred and may be added later.
- **State is a partial pressure per gas, in bar.** Total pressure is their sum. Earth today is about 0.78 bar nitrogen, 0.21 bar oxygen and 0.0004 bar carbon dioxide. Partial pressures let each gas have its own sources and sinks, such as volcanoes adding carbon dioxide, weathering and life removing it, and photosynthesis adding oxygen. Nitrogen is largely inert and cycles slowly.
- **Oxygen starts at zero** on a barren planet, since free oxygen needs photosynthesis.
- **Starting pressure follows planet radius: Decided.** Total starting pressure rises linearly with radius, from 0.6 bar at the smallest planet (Mars-sized, 3,389.5 km) to 1.6 bar at the largest (2.5 times Earth, 15,927.5 km). An Earth-sized planet therefore starts at about 0.84 bar. This is one function in the core, so changing the curve later is a one-line edit.
- **Starting composition is fixed, not a player dial: Decided.** The ratio is chosen to give life the best chance of forming. **Earth-like carbon dioxide: Decided (2026-12-03).** The start is 0.04% carbon dioxide by pressure (Earth's share today) and the rest nitrogen, so about 0.837 bar of nitrogen and 0.00034 bar of carbon dioxide on an Earth-sized planet. Nitrogen is the buffer gas that gives the atmosphere body, and carbon dioxide supplies carbon and warmth. The earlier proposal of 3% carbon dioxide (an early-Earth value) made the default planet hot, about 27 °C on average; the Earth-like share gives an Earth-like 13.8 °C.
- **The composition is tuned against the climate, not just argued.** The test is that an Earth-sized planet at the default orbit (3.8) ends up with liquid water over most of its surface. If the climate model says otherwise, adjust the ratio and record the change here.
- **A consequence:** the ratio is the same at every orbit, so orbits near the cold edge of the zone start colder. That fits the player-chosen difficulty in 3.8.
- **Water vapour is not a global gas.** It is the strongest greenhouse gas, but it depends on local temperature and ocean cover, so the climate layer computes it per cell as humidity.
- **The gas list is data, not code.** Adding methane later means adding an entry with its sources, sinks and greenhouse strength, not changing the layer's structure.
- **A feedback loop, handled with a lag.** Climate depends on the atmosphere, and life and geology depend on the climate and then change the atmosphere. The atmosphere layer reads the previous step's results from those layers, so there is no circular dependency within a step.
- **In the first slice only size and sun distance act.** Geological activity is a fixed stand-in, and biological processes contribute nothing, because life does not exist until milestone 3. The layer is built from the start to accept all four inputs, so adding them later changes no interfaces.

### 3.8 Star and orbit: **Decided**

**The planet's orbit stays within the habitable zone: Decided.** The player sets the semi-major axis (the orbit's average distance) only within the zone. Eccentricity can still carry the planet in and out of the zone over a year, and that is the player's choice to make the game harder. The interface should show the zone as a band and mark when an orbit's closest or farthest point leaves it.

**The star varies only by moving the habitable zone: Decided.** This gives the player a knob over the length of a year. The knob is the habitable-zone distance *D*: the distance at which a planet receives the sunlight Earth receives today. It runs from Mercury's orbit equivalent (0.387 AU) to Saturn's (9.537 AU), and anywhere between. Playtesting focuses on *D* = 1 AU, an Earth-equivalent orbit.

**Proposed:**

- **A luminosity knob, not a stellar model.** The star's brightness in solar units is `L = D²`, which puts the zone at distance *D*. Star type, colour, spectrum, size and lifetime are not modelled, and the star's brightness never changes over time (**Decided**). Real stars brighten over billions of years, which would eventually make any planet uninhabitable and put a cap on how long a society could be played. The game distorts the fact on purpose. A star as bright as 91 Suns (the Saturn end) is not a realistic long-lived star, and the game does not pretend otherwise.
- **Star mass stays at one Sun.** Orbital mechanics then use Kepler's third law with a fixed mass: the year is `a^1.5` Earth years, with the semi-major axis *a* in AU. A planet at Mercury's distance gets Mercury's 88-day year, and one at Saturn's gets Saturn's 29.5-year year.
- **Zone edges by sunlight.** The habitable zone is the range of semi-major axes where the planet receives between about 1.107 and 0.356 times Earth's sunlight, taken from published estimates for the inner and outer edges of the zone around a Sun-like star. Sunlight is `(D/a)²`, so the zone runs from about 0.95 *D* to 1.68 *D*. These are limits on the control, not climate results: the climate model decides what temperature a given orbit produces.
- **Eccentricity raises average sunlight.** The orbit-averaged sunlight is `1/(a² √(1−e²))`, about 6% higher at *e* = 1/3 than on a circular orbit of the same *a*. This is a test case for the orbit code.

| Zone position *D* | Star brightness | Allowed semi-major axis | Year length |
| --- | --- | --- | --- |
| 0.387 AU (Mercury equivalent) | 0.15 Suns | 0.37 to 0.65 AU | 81 to 191 days |
| 1.0 AU (Earth equivalent, default) | 1 Sun | 0.95 to 1.68 AU | 338 days to 2.2 years |
| 9.537 AU (Saturn equivalent) | 91 Suns | 9.1 to 16.0 AU | 27 to 64 years |

The default new planet is *D* = 1 AU and *a* = 1 AU, which gives Earth's sunlight and year.

**Steering: presets and a tuning band (sprint 2).** The ranges in 2.5, 3.6 and this section let the player build planets on which a society could never develop. The design direction (see [design-notes.md](design-notes.md), "Steering: nudge toward a living planet") narrows them: a new game picks one preset on each of six axes (size, day length, tilt, orbit, year length, oceans), labelled by difficulty, and play allows only a small band around them, which the core enforces. A test creates every combination and checks it holds liquid water. The ranges above stay as the engine's limits, open in developer mode. Details are in the decision log.

## 4. Sim and Godot boundary

### 4.1 Core and bindings split: **Decided**

`sim/core` is pure C++17 and never includes Godot headers. `sim/bindings` is a thin GDExtension layer that converts types and forwards calls. All simulation logic lives in the core. The core is built into native tests that run without Godot (`scons tests`).

### 4.2 Threading and data flow: **Proposed**

- The sim runs on its own thread, advancing the clock independently of the render frame rate.
- Godot never reads live sim state. The sim publishes immutable **snapshots** of the data the view needs (per-cell values for the current overlay, plus events), and Godot reads the latest one.
- The player's actions go the other way as **commands** queued to the sim and applied at a safe point in its loop.
- Large per-cell arrays reach Godot as packed arrays or textures, not as per-cell objects or per-cell calls across the binding boundary.

Why: it keeps the render smooth during heavy simulation, avoids locking, and keeps the bindings thin.

### 4.3 What Godot owns: **Proposed**

Godot owns rendering, camera, UI, input and audio. It does not own or modify simulation state. It sends commands and displays snapshots.

## 5. Rendering the globe

### 5.1 Approach: **Proposed** (settled by the sprint 1 prototype, awaiting review)

Per-cell data in three data textures, drawn on one of two meshes. The player sees a mesh of triangles joining the cell centers (one per cell corner), coloured per pixel from the cells' interpolated values, so no hexes show (sprint 2). Developer mode shows the sprint 1 mesh of hex-cell fans with crisp per-cell colours. Both hold the frame-rate floor with a wide margin. Details are in the decision log (rendering approach; True colour and smooth sampling). The flatten-on-zoom behavior is not built yet; with this approach it would be a vertex-shader blend between the sphere and a local map projection.

### 5.2 Requirements any approach must meet

- Spin and zoom a 3D globe, flattening toward a map view as the player zooms in.
- Switch overlays (climate, tectonics, later trade and score metrics) without rebuilding geometry.
- Draw the painterly base and the data-forward overlays (design notes, "Look and zoom levels").

## 6. Testing and measurement

- **Native tests (doctest)** cover the core: grid invariants, determinism (same seed gives identical state), and layer rules on small planets.
- **Property checks** where cheap: neighbor relations symmetric, per-cell area sums to the sphere's area, every cell reachable.
- **Performance budget:** set explicitly per milestone, and measured, not assumed. Measure tick time per layer and per resolution level before raising the level cap in 2.2. Report numbers with the machine they were measured on.
- **The render thread is never starved. Proposed:** simulation worker threads are capped so some hardware threads stay free for rendering, UI and audio. The cap is set by measurement. Publishing a snapshot to Godot must not cause a frame to exceed 16.7 ms.
- **Frame-rate check:** the frame-rate requirement in section 1 is verified with a repeatable run (a scripted camera path and time speeds on a reference planet) that reports average and 1% low frame rate.
- **Godot-side checks:** a headless run of the project loads the extension and prints the core's output, as a smoke test of the bindings.

## 7. Milestone 1 target

The first playable slice (see [ROADMAP.md](../ROADMAP.md), milestone 1) is done when all of this is observable:

- A hex-sphere planet appears in Godot as a 3D globe the player can spin and zoom, at the level chosen for its size.
- A new planet can start from a seed, a hand-authored template or a blank slate.
- Time can be paused and run at several speeds.
- The player can change the habitable-zone position, the planet's orbital distance within the zone, axial tilt, day length, eccentricity and ocean level, and can raise mountains and carve ocean basins with brushes. Planet radius can be changed within the bounds in 2.5, though only Earth-sized is tuned. The climate overlay visibly updates after each change.
- Seasons appear when tilt or eccentricity is non-zero, and a tidally locked planet shows a permanent day side and night side.
- The atmosphere responds to sun distance and planet size, and its effect on temperature is visible in the climate overlay.
- An Earth-sized planet at level 8 holds the 60 fps floor (1% lows) on the reference hardware at 2560 × 1440 while the simulation runs.
- Climate shows believable large-scale structure: equator-to-pole temperature gradient, wet and dry latitude bands, rain shadows behind mountains, and warm and cold coastal currents.
- A planet can be saved and loaded and reproduces the same state.
- Core grid and climate behavior are covered by native tests, and `scons tests` passes.

## 8. Open questions

**Needed in milestone 1:** the rendering approach (5.1) and the seeded generation algorithm (2.6). Sprint 1 settled both for now (see the decision log); both await the author's review.

**Deferred to much later development, by decision:** everything else below.

- [ ] Whether level 9 is affordable, which depends on measurement (2.2). It decides whether super-Earths get finer cells, and is not urgent while Earth-sized is the tuned size. First measurement (sprint 1): not affordable as built; see the decision log.
- [ ] Local detail beyond the global grid for city-scale zoom (2.4).
- [x] Rendering approach for the globe (5.1): hex-fan mesh with data textures (sprint 1, awaiting review).
- [x] Algorithm for seeded terrain generation (2.6): noise first (sprint 1); plates once tectonics exists.
- [ ] The final list of first templates (2.6). Sprint 1 drafted three (supercontinent, archipelago, twin continents) for review.
- [x] Terrain editing: undo and redo in the sandbox, and whether gravity limits maximum relief (3.5). Both decided on 2026-12-03.
- [ ] HDR and 10-bit output: whether Godot 4.7 supports it on the renderer we use, and whether it is worth the work (a presentation item, milestone 8).

## Decision log

Dated decisions made while building, including deviations from Proposed entries. Newest last.

- **2026-12-03, grid construction (2.3).** Cells are the vertices of an icosahedron subdivided at frequency 2^level, with two pentagons at the poles. Points use sine-weighted barycentric interpolation (edges are exact great-circle slerps), which brings the largest-to-smallest cell area ratio from 2.05 (normalized linear interpolation) to 1.24 at level 6. Cell polygons are Voronoi cells: each corner is the circumcenter of one triangle of the subdivision, so `cell_at` (nearest center) agrees with the drawn cells. Level 8 builds in about 0.25 s and `cell_at` takes about 0.35 µs (Ryzen 7 7800X3D). Grids are cached per level and shared, immutable, between planets.
- **2026-12-03, level links (2.2).** A fine cell's parent is the coarse cell with the nearest center. Smooth fine-from-coarse interpolation uses barycentric weights over the coarse triangle that contains the fine center.
- **2026-12-03, no exceptions in the core.** godot-cpp builds with `-fno-exceptions`, and the core shares its flags. Broken invariants abort through `SOCIETAS_CHECK`; recoverable errors (bad save files, bad input) are return values.
- **2026-12-03, orbit stored relative to the zone (3.8).** The core stores the orbit as `orbit_ratio = a / D`, clamped to the zone (0.950 to 1.676). Moving the zone slider then changes the year and keeps the planet's sunlight, which is what the zone knob is for. The semi-major axis is `D × orbit_ratio`.
- **2026-12-03, orbit geometry (3.6).** Time 0 is perihelion, and the spin axis leans so that perihelion is the northern winter solstice (as on Earth today). At time 0 the star is over longitude 0. Day length is the sidereal rotation period; the solar day follows from it and the tilt (above 90° the same spin is retrograde). A tidal lock is a 1:1 lock that turns with the orbit, so the subsolar point stays at longitude 0 when the orbit is circular. Non-locked day length is capped at 100 years.
- **2026-12-03, atmosphere sources and sinks (3.7).** CO2 has a fixed volcanic source (0.04 bar per million years, the geology stand-in) and a silicate-weathering sink that grows with temperature; every gas has a small thermal-escape loss that grows with sunlight and falls with escape velocity. These rates are geological, so nothing changes visibly at the slice's time speeds. Greenhouse forcing is `5.35 ln(pCO2 / 280 ppm)` W/m² plus `8 ln(P / 1 bar)` W/m² of pressure broadening, relative to a 1 bar pre-industrial Earth. Heat transport scales with the square root of total pressure.
- **2026-12-03, seeded generation algorithm (2.6, 8).** Noise-based for now. The continent signal is domain-warped fractal gradient noise (Perlin's improved noise with a permutation shuffled by the sim's own generator) sampled at the cell's unit-sphere position. The land threshold is the 70th percentile of that signal over a fixed reference set (the level-5 cell centers), so about 30% of the surface is land and every level splits land and sea in the same place. Land gets lowlands rising inland plus ridged-noise mountain ranges; sea gets a shelf, a slope to the abyssal plain and ridged mid-ocean rises. Plate-based generation can replace it once tectonics exists.
- **2026-12-03, templates (2.6).** Templates are 1024 × 512 equirectangular 16-bit grayscale PNGs in `game/assets/templates/` (Git LFS), with sample 0 to 65535 mapped linearly to −11,000 to +9,000 m. The core decodes them from bytes with the vendored `stb_image` (so exported builds can pass bytes read from `res://`). The `.import` files keep the PNGs as raw files rather than textures. `tools/make_templates.py` (numpy) builds the first three from fixed seeds and parameters: supercontinent, archipelago and twin continents, each with its lesson in `templates.json`. They are drafts for the author to review.
- **2026-12-03, blank slate and brushes (2.6, 3.5).** A blank slate is a uniform +200 m: bare rock at the default ocean level, a water world once the ocean is raised above it. Brushes use a cosine falloff over a radius in km; the smooth brush diffuses inside the footprint for a number of iterations that scales with (kernel width / cell width)², so its kernel is also a fixed size in km. Raise and lower clamp elevation to ±12,000 m.
- **2026-12-03, clock and commands (3.2, 3.3).** The sim ticks at a fixed 30 Hz of wall time with a fixed dt per speed (1 hour, 1 day, 1 week, 1 month, 1 year or 10 years per second; default 1 month per second). Commands (set parameters, brush stroke, set speed, pause) are applied at a tick boundary and recorded with that tick. Replaying the log on the same start reproduces the state hash exactly. If the machine cannot keep up, simulated time runs slower than wall time, but never differently.
- **2026-12-03, saves (3.3).** A save is the full state, not only seed and edits: header (magic, version 1), start configuration, parameters, clock, every layer's arrays and the command log. Loading never needs the template file, and a loaded planet continues bit-identically. Malformed files are rejected with a message and leave the current planet untouched. Changing the radius re-forms the planet: the starting atmosphere follows the new radius, and if the level changes, the elevation is resampled onto the new grid.
- **2026-12-03, climate grid (2.2, 3.1).** The climate runs on a coarse grid two levels below the display grid (level 6, about 110 km cells, for an Earth-sized planet) and is downscaled to the display grid every snapshot. Large-scale transport then converges in a few iterations; fine detail comes back through the fine elevation: lapse rate, snow line, land and sea at the true coastline, and windward and lee rain from the fine slopes. Measured on the reference machine: a climate tick takes about 13.5 ms and the downscale to 655,362 cells about 7.4 ms on 4 threads.
- **2026-12-03, temperature rules (3.4).** Each coarse cell has a land and an ocean surface. Equilibrium temperature solves grey-body cooling `ε(T) σ T⁴` against absorbed sunlight, with ε = 0.607 for the reference atmosphere, lowered by the atmosphere layer's forcing and by water vapour (0.0022 per kelvin above 15 °C); Budyko-style heat transport toward the global mean (2.9 W/m²/K, scaled by the square root of pressure and up to 2.2× for slow or locked spin); land-ocean air exchange weighted by a maritime factor (distance to the coast, and upwind distance in the prevailing wind); and gyre currents at basin edges (±22 W/m²). Temperature relaxes toward equilibrium exactly (exponential), with 40 m of ocean mixed layer and a thin land layer, which gives seasonal lag and mild coasts. Albedo rises with sea ice and snow. With the reference atmosphere (1 bar, 280 ppm CO2) an Earth-like planet averages about 13 °C, about 25 °C at the equator and about −19 °C at the poles.
- **2026-12-03, sunlight across a step (3.2).** Insolation is averaged over each tick: daily means sampled across the step when the tick is longer than half a solar day, the instantaneous sun otherwise (and always when tidally locked). Fast speeds therefore average the seasons instead of aliasing them, and slow speeds show the day-night cycle on slow rotators.
- **2026-12-03, winds and rain (3.6).** Winds follow circulation bands: `3 √(24 h / day)` cells per hemisphere, clamped to 1 to 6, centred on a thermal equator that follows the sun; a tidally locked planet gets a day-to-night flow toward the substellar point. Moisture evaporates from open, warm water, is carried by the wind (Gauss-Seidel sweeps toward steady state, warm-started each tick), and rains out at a base rate raised by rising air, lowered by sinking air, raised by forced uplift on windward slopes, lowered on lee slopes, and capped by what the (elevation-cooled) air can hold. Biomes are a Whittaker-style table of annual temperature and rainfall; on a lifeless planet they are the potential biomes.
- **2026-12-03, default atmosphere result (3.7).** The Proposed start (97% N2, 3% CO2 by pressure, 0.84 bar) passes the liquid-water test: on the default planet the ocean covers about 70% of the surface and stays liquid everywhere, so the ratio was not changed. The planet is warm, though: about 26 to 28 °C global mean with tropical seas near 38 °C, because 0.025 bar of CO2 is about 90 times pre-industrial. Lowering CO2 to about 0.5% would give a temperate start; this is left for the author to decide.
- **2026-12-03, Earth-like starting CO2 (3.7), author's decision.** The author decided the default carbon dioxide share stays Earth-like: the start is now 0.04% CO2 and 99.96% N2 by pressure. On the default planet (seed 1) this gives a 13.8 °C global mean, about 27 °C at the equator, −19 °C at the poles, ice caps poleward of about 65° and 86% of the ocean liquid. The default-planet test now also requires a temperate mean (5 to 20 °C).
- **2026-12-03, steering toward habitable planets (2.5, 3.6, 3.8), author's direction.** After the first playtest the author set a design direction: constrain the orbit and planet controls much more tightly so the player can't stray into a planet where a society can never develop, make preset sizes, spins and orbits the way the player picks difficulty, and keep nudging the player toward a planet that can host life as we know it. Recorded in `design-notes.md`; no controls were changed yet.
- **2026-12-03, standalone playtest build.** `tools/export-playtest.ps1` exports the game as `Societas.pck` and pairs it with the Godot runtime (renamed `Societas.exe`) and the simulation DLL in `build/playtest`. Godot loads a `.pck` that shares the executable's name, so no export templates are needed. A proper export with templates comes with the title screen and packaging work.
- **2026-12-03, threading (4.2).** `SimRunner` owns the simulation on its own thread at 30 Hz and publishes an immutable `Snapshot` (display-grid fields plus two RGBA half-float textures) every second tick while time runs, and after every command while paused. New planets and loads are built aside and swapped in, so the view keeps working during the seconds a new planet takes. `explain` and `save` lock the simulation between ticks. Downscaling uses 4 worker threads, leaving the rest of the 16 hardware threads to Godot.
- **2026-12-03, rendering approach (5.1, settled).** The globe is one mesh of hex-cell fans on the unit sphere: cell centers plus the shared Voronoi corners (about 2 million vertices and 3.9 million triangles at level 8). Each vertex carries up to three cell ids; the vertex shader displaces it by the average surface height of those cells (×30 exaggeration, sea surface at the ocean level), so the surface has no cracks. The fragment shader reads the cell id as a flat varying from the fan's first vertex, so colours stay crisp per cell. Two RGBA half-float data textures (2048 wide, indexed by cell id) carry elevation, temperature, rainfall, ice, biome, wind and annual temperature; overlays switch by a shader uniform and never touch geometry. Lighting is computed in the shader: relief from screen-space facet normals, a day-night terminator from the sun direction (faded out when the day spins faster than about one turn per second of real time), and an additive fresnel atmosphere rim. Wind arrows are a MultiMesh on the level-4 cell centers that reads the wind from the same texture. The core builds the mesh (`build_globe_mesh`); the bindings convert the core frame (z north) to Godot's (y up). A prototype rendered correctly at the first try, so the smooth-sphere alternative was not built.
- **2026-12-03, moisture mixing.** Moisture also mixes with every neighbour at 0.35 per day (eddies). Without it, convergence lines piled water into single coarse cells and showed as a dotted line of rain.
- **2026-12-03, inspector without blocking.** The view picks a "watched" cell; the sim thread computes its explanation into each snapshot, so selecting a cell never waits on the simulation lock. A synchronous `explain` remains for tools and the smoke test.
- **2026-12-03, partial parameter commands.** A parameter command carries a field mask, and the core merges it onto the current parameters when it applies the command. Before this, the bindings filled the missing fields from the last published snapshot, so two quick changes (a slider drag, then a checkbox) could undo each other. Found in the end-of-sprint review.
- **2026-12-03, measured costs and level 9 (2.2, 6).** On the reference machine (Ryzen 7 7800X3D, RX 9070 XT), level 8 with climate level 6: climate tick about 12 to 15 ms, snapshot build (downscale plus texture packing) about 21 ms before packing went parallel, terrain-derived refresh after a brush stroke about 18 to 22 ms, planet creation with four years of spin-up about 3.5 s. Level 9 (climate level 7): tick 57 ms, snapshot 121 ms, creation 14 s. Level 9 is therefore not affordable on the 30 Hz sim thread without work (a parallel climate step, or keeping the climate at level 6 under a level-9 display grid); the cap stays at level 8. Rendering is far from the limit: about 600 fps average and 130 to 160 fps 1% lows at 2560 × 1440 (see the sprint report).
- **2026-12-03, sprint 2 direction (2.5, 3.2, 3.5, 3.6, 3.8, 5), author's decisions.** Recorded in `design-notes.md`:
  - Presets on six separate axes (size, day length, tilt, orbit, year length, oceans), labelled by difficulty, with an Earth-like reset. Tidally locked is the hardest day-length preset.
  - A guiding principle for the science: "Get your facts first, and then you can distort them as much as you please" (design notes). Every distortion of a real value is logged with the real value and the reason.
  - A small tuning band around the chosen presets during play.
  - Geological time speeds up to 1 million years per second.
  - Gravity limits relief.
  - Undo and redo of about 50 steps, not saved.
  - Named save slots with an autosave.
  - Climate tuned slightly exaggerated for readability.
  - True colour as the default view: lifeless rock in browns, greys and beiges, with green reserved for life.
  - No visible hexes outside a developer mode.
  - A modern instrument-panel UI.

  The sprint 2 brief and plan are in `docs/sprints/02-planet-you-can-shape.md` and `docs/sprints/02-planet-you-can-shape-plan.md`.
- **2026-12-03, atmosphere not in balance at the start (3.7), found while planning sprint 2.** At the Earth-like start (0.00034 bar of CO2, 13.8 °C), the volcanic source (0.04 bar per million years) is about three times the weathering sink (about 0.013 bar per million years). At sprint 1's speeds this is invisible. At geological speeds the default planet would warm within seconds of play. Sprint 2 retunes both so that the Earth-like start is the equilibrium.
- **2026-12-03, geological speeds (3.2), sprint 2.** Five speeds follow the sprint 1 six: 100, 1,000, 10,000, 100,000 and 1 million years per second, still at a fixed 30 Hz tick (about 33,000 years a tick at the top speed). The climate runs in an annual mode whenever a tick covers at least half of the planet's year, which is every geological speed on the preset planets. The flag is derived from the speed and the orbit, never stored, and the HUD reads it to switch the clock to the planet's age and the readouts to "annual mean". The orbit phase and the spin angle use `fmod` of the period, so the sun stays exact billions of years in (tested at 4 billion years).
- **2026-12-03, the climate's annual mode (3.2, 3.4), sprint 2.** For steps of a year or more, the climate sees a whole year: annual-mean sunlight from 24 points of the orbit (cached per orbit, so a geological tick samples no orbit at all), the annual-mean wind pattern (thermal equator at the equator; a locked planet's mean substellar point), and every surface at its annual-mean equilibrium. Ice and snow come from that mean plus an estimate of the seasonal swing, `S1 (1 − albedo) / √(λ² + (C ω)²)` for the yearly harmonic S1 of the cell's sunlight, its heat capacity C, restoring strength λ and the year's frequency ω, averaged in closed form over a sinusoidal year. Without the swing, a cell with an annual mean just above freezing would never ice over in winter. Two solves keep a step consistent with itself: one Newton step on the global mean that heat transport pulls toward, and a per-cell solve of the ice-albedo balance. Without them a nudge took about 30 ticks to settle, which at 1 million years per second is a million years and made the result depend on the speed; with them it settles in 2 to 3 ticks, and 1,000 and 1 million years per second end within 0.1 °C and 0.2% of CO2 after a million years. Cost at level 8: an annual tick takes about 14 ms, against about 12.5 ms for a seasonal one. Two refinements came with the preset sweep (phase 2): the year's mean of T⁴ (a planet with strong seasons radiates more than a steady one), and an albedo from the sunlight-weighted ice cover, with the cover's own lag (ice that forms in the dark and melts by spring reflects little; sea ice that lingers into spring reflects more). On the default planet at level 6 the annual mode averages 15.5 °C against 16.1 °C over a year of seasons, and 15.2 against 15.2 °C at level 5. At high tilt the annual mode still ran 2 to 4 °C warmer than the seasons it stands for (60° tilt: 17.4 against 14.7 °C); found and fixed after the sprint 2 review (see "the annual mode matches the seasons at high tilt" below).
- **2026-12-03, carbonate-silicate balance (3.7), sprint 2.** Facts first. Volcanic outgassing on Earth is about 0.26 Gt of CO2 a year (Gerlach 2011; estimates 0.13 to 0.44), and 1 ppm of CO2 is about 7.8 Gt, so the source is about 0.04 bar per million years: sprint 1's stand-in was already the real rate and stays. Silicate weathering keeps its sprint 1 law (√p, and a factor e per 13.7 K of warming, after Walker, Hays and Kasting 1981) but is now calibrated to balance the source exactly at the default planet's start: its CO2 (0.04% of 0.838 bar) and its global annual mean in the annual mode, 15.7 °C (recalibrated after the phase 2 climate changes; 15.45 °C after the later annual-mode fixes, below). Sprint 1's "13.8 °C" was the global mean at time 0, which is northern winter; the default planet's annual mean is 15.1 to 15.7 °C. The atmosphere now reads the global annual mean, not the instantaneous one. Over 10 million years at 1 million years per second the default planet's CO2 goes from 335.1 to 334.8 µbar (final build) and its temperature stays within 0.7 °C of the start (the drop is the switch from the seasonal spin-up to the annual mode).
- **2026-12-03, the thermostat's response time (3.7), sprint 2.** CO2 exchanges with the ocean, which holds most of the carbon. After the sea floor's carbonate re-dissolves (thousands of years), about 7 to 10% of added CO2 stays airborne (Archer 2005), so a change in the air needs about 12 times as much carbon: an ocean buffer of 12 divides the CO2 sources and sinks. With it the model's e-folding time after an orbit nudge is about 230,000 years (final build; 230,000 to 247,000 across the tuning runs), against about 240,000 in Earth-system models (Colbourn et al. 2015). No distortion was needed: the real rates are readable at 100,000 years per second (a few seconds) and 1 million years per second (under a second).
- **2026-12-03, a stable atmosphere step (3.7), sprint 2.** Each gas steps by backward Euler with the temperature held for the step, solved exactly for `u = √p`: `(1 + h·escape) u² + h·k u − (p + h·source) = 0`, with `h = dt / buffer`. It never goes negative and approaches the balance for that temperature without overshooting, at any step length. Because the temperature lags one step, the change per step is also capped at a factor of e^0.25; the cap binds only on 33,000-year steps far from balance. NaN temperatures are treated as the reference.
- **2026-12-03, ice-albedo hysteresis, found in sprint 2.** The model's ice-albedo feedback is strong enough to be bistable at some ice-edge cells. Nudging the orbit out by 0.02 and back can leave more ice than before. Measured on a level-5 planet during tuning (with an ocean buffer of 24): 14.5 °C at 352 µbar of CO2 before the round trip, 13.4 °C at 446 µbar after it. Real climates show the same kind of hysteresis. It is left in; the habitability checks run from the start state.
- **2026-12-03, history buffer (3.7), sprint 2.** The core keeps the last 512 samples of time, CO2, total pressure and global annual mean temperature, one sample every 4 ticks while time runs. The buffer therefore spans about 68 seconds of real time at any speed: 6.8 million years at 100,000 years per second. It is simulation state (hashed and saved), and the HUD draws it as a small chart. The plan put it under `atmosphere/`; it lives in `sim/history.h` because it records the climate too.
- **2026-12-03, save version 2 (3.3), sprint 2.** Version 2 adds the climate's seasonal-swing fields and the history buffer. Version 1 saves from sprint 1 still load: they get zero swing and a history that starts at load time. A version 1 fixture written by the sprint 1 code (`sim/tests/data/v1_level4.societas`, Git LFS) is loaded, checked, continued at geological speed and re-saved in the tests; damaged copies of it are refused with a message.
- **2026-12-03, presets as data (2.5, 3.6, 3.8), sprint 2.** `planet/presets.h` holds six axes of options, each with a stable id (saved), a name, a one-line summary and a difficulty, and the planet fields it sets. Earth-like is the gentle option on every axis: Earth's radius, a 24-hour day, 23.4° of tilt, a/D 1.00 with e 0.017, the zone at 1 AU and 70% ocean. The difficulty summary counts the non-gentle choices and names the harshest ("Moderate: 2 harder choices"). The values are the plan's first proposal except where the habitability test moved them (next entries); they await the author's review.
- **2026-12-03, ocean share from the terrain (2.6), sprint 2.** The oceans preset sets a share of the surface under water, and creation solves the ocean level as that area-weighted percentile of the planet's elevations (ties broken by cell id). Any seed or template therefore gets 45%, 70% or 90% sea. The blank slate is uniform, so it floods entirely: a shallow water world to raise land from.
- **2026-12-03, the tuning band (3.6, 3.8), sprint 2.** In play the core clamps every parameter command into a band around the presets' values: tilt ±3°, day length ±15%, a/D ±0.02, eccentricity ±0.02, ocean level ±150 m, and the zone distance ±5% (the plan did not list the zone; ±5% changes only the year's length, by ±7.5%). The radius and the tidal lock are fixed, since changing them re-forms the planet. The band's centre is saved with the planet. A `SetDeveloperMode` command opens the engine's full ranges and is recorded like any other command, so replay stays exact; closing developer mode brings the parameters back into the band. The HUD reads the limits from the snapshot, so its sliders span the band.
- **2026-12-03, habitability test (sprint 2).** Every combination of presets (4 × 4 × 4 × 4 × 4 × 3 = 3,072) is created at grid level 5 with climate level 4 and assessed three times: as created (after its seasonal spin-up), after 5 million years at 1 million years per second, and after one more planetary year back at 1 year per second. It passes when more than half of its ocean is liquid year-round and its global mean is between 0 and 30 °C; a tidally locked planet passes when more than half of the ocean in its twilight band (60° to 120° from the star) is liquid. The default test run checks 274 combinations (the corners, each option with the rest Earth-like, and every 16th combination) in about 9 s on 14 threads; the full sweep is the test case `every preset combination starts and stays a living planet (all)`, skipped by default, about 105 s. Final result of the full sweep: all 3,072 pass all three checks, with mean temperatures from 4.5 to 24.2 °C after 5 million years and at least 59% of the relevant ocean liquid.
- **2026-12-03, presets moved by the habitability test, sprint 2.** Cool was a/D 1.10 (17% less sunlight): it froze over even with everything else Earth-like, and CO2 could not thaw it in 5 million years (a real snowball needs about 0.1 bar). It is now a/D 1.02 (4% less sunlight). Very long year was the zone at 2.5 AU (a 4-year year): with Cool and a steep or extreme tilt, its 2-year winters froze the planet. It is now the zone at 2.0 AU (a 2.8-year year). Each change alone left failures; both together pass.
- **2026-12-03, a deeper ocean mixed layer (3.4), sprint 2.** Facts first: Earth's ocean mixed layer averages about 50 to 70 m, and energy-balance models commonly use about 70 m. Sprint 1 used 40 m, which let a long, strongly tilted year freeze the ocean in winter (a 60° tilt with a 4-year year fell to −10 °C in the seasonal mode while the annual mode stayed at 16 °C). The mixed layer is now 70 m (2.9 × 10⁸ J/m²/K). The sprint 1 seasonal tests still pass; the default planet's annual mean rose from about 15.1 to 15.7 °C.
- **2026-12-03, tidally locked planets: a bent heat transport (3.6), sprint 2.** Distortion, logged. Facts: tidal locking within a Sun-like star's habitable zone is unlikely (it happens mostly around dim red dwarfs), and climate models of locked ocean planets find that ocean currents carry heat from the day side and push open water past the terminator, mainly along the equator. This model has no currents on a locked planet. The heat transport toward the global mean on a locked planet was 2.2 times the Earth value (sprint 1); with it, 40 to 50% of the twilight band's ocean stayed liquid, and the night half froze. It is now 5.5 times, standing in for the missing ocean transport: at 5.0 every locked combination passed with a margin of 0.8%, and 5.5 leaves room for later tuning. The night side warms as a result; the day side cools.
- **2026-12-03, save version 2, completed in phase 2.** Version 2 also stores the preset ids per axis (so reordering a table never changes a save), the band's centre and the developer-mode flag, and each recorded command gains one byte for its flag. Version 1 saves load as Earth-like presets with the band centred on their parameters, outside developer mode.
- **2026-12-03, gravity's limit on relief (3.5), sprint 2.** `relief_limits(radius)` in `planet/` gives 9,000 m above the datum and 11,000 m below it on Earth, scaled by Earth's gravity over the planet's (facts: Everest stands 8.8 km above sea level, the Challenger Deep is about 11 km down, and the height rock can hold up scales inversely with surface gravity). With this model's gravity that is about 16.9 km up on a Mars-sized planet and 3.6 km on the largest. It replaces the old ±12,000 m clamp. Brushes clamp per cell and report when they hit it; seeded and template terrain is clamped at creation, and again when a developer-mode radius change alters gravity. The ocean level keeps the engine's ±12,000 m range. The view turns the cursor ring amber while a stroke presses against the limit, flashes a message once per stroke, and the inspector names the limit on a cell that sits at it.
- **2026-12-03, undo and redo (3.5), sprint 2.** Undo, redo and the brush grouping are commands in the core (`BeginStroke`, `EndStroke`, `Undo`, `Redo`), recorded in the log, so replaying a log that contains them reproduces the state exactly. A drag from mouse-down to mouse-up is one step that stores only the cells it changed (before and after); a stroke outside a drag is a step of its own; a parameter change stores the parameters before and after. Each stack keeps 50 steps, and a new action clears redo. Undo restores elevation and settings and marks the terrain for its refresh; the clock, climate and atmosphere carry on. Restored settings pass through the current limits, so undo never leaves the band. A radius change (developer mode only) re-forms the planet and clears both stacks, since their cells belong to the old body. The stacks are not saved (author's decision) and are left out of the state hash, which covers what a save holds.
- **2026-12-03, the title flow (4.3), sprint 2.** The game opens on `title.tscn` (New game, Load game, Options, Quit). New game (`new_game.tscn`) picks the start, the seed and one preset per axis, each labelled by difficulty, with an Earth-like reset and the overall difficulty from the core's summary. An autoload, `Game`, carries the chosen start (a new-planet configuration or a save slot) into `main.tscn`, which no longer builds a planet of its own. Run with command-line arguments (the benchmark, screenshot and review-kit tools), the title goes straight to the default Earth-like planet, so the tools are unchanged. Esc in play first turns off the brush and closes the inspector, as before, and otherwise opens the pause menu (Resume, Save, Load, Options, Quit to title), which pauses the simulation and restores the previous pause state on close.
- **2026-12-03, named save slots (3.3), sprint 2.** Saves live in `user://saves/<slot>.societas`, the slot id made from the player's name for it (lower case, digits and underscores). A version 2 file starts with a size-prefixed header: name, real date (from the game; the core keeps no wall clock), simulated time, and a summary of the start and presets. The slot list reads the first 8 KB of each file through `Simulation::read_info` and never loads a whole planet; version 1 files show their simulated time and "saved by an earlier version". Saves are written on the sim thread between ticks, to `<path>.tmp` and then renamed over the slot, so a failed write never destroys the previous save and the view never waits. F5 and F9 quicksave and quickload a "Quicksave" slot; sprint 1's single `user://planet.societas` is no longer read (copy it into `user://saves/` to load it).
- **2026-12-03, autosave (3.3), sprint 2.** Every N real minutes (Off, 2, 5, 10, 15 or 30; default 5) the game asks the sim thread to save to the `autosave` slot, first moving the existing autosave to `autosave_previous`. It skips while a planet is being created or loaded, and tool runs never autosave.
- **2026-12-03, options and the shared theme (4.3), sprint 2.** Options (window size, fullscreen, vsync, interface scale, autosave interval, developer mode) apply at once and live in `user://settings.cfg`; Godot owns them and none enters the simulation. A window size at or above the screen's usable area means a maximized window. The interface scale is the root viewport's content scale. One theme serves every screen: a plain instrument panel (graphite panels with hairline borders, light grey text, one amber accent for headings, focus and selection). It is built in code in `scripts/ui/ui_theme.gd` rather than stored as a `.tres` resource, so it reads and diffs as code; the Game autoload shares one instance.
- **2026-12-03, a scripted walkthrough of the play scene, sprint 2.** `tools/smoke-test.ps1` now also runs `game/tests/flow_test.gd` headless through `main.tscn`: geological time and a nudge, undo of a drag, a save to a named slot, the slot list, loading it back, listing and loading a version 1 save, the autosave rotation and the settings file. It uses its own folder (`user://test_saves/`) and settings file, so it never touches the player's saves.
- **2026-12-03, True colour and smooth sampling (5.1), sprint 2.** The Terrain view is now True colour and stays the default: sea by depth with sea ice; bare rock from pale beige (dry) to dark basalt (wet, by annual rainfall), greyer and paler with height; snow and ice. It reads only surface state from the simulation, never the potential-biome table, and has no green: the smoke test fails if any True colour entry has a hue between 70° and 170° with visible saturation. The player's globe is a second mesh: one vertex per cell center and one triangle per cell corner, joining the three cells that meet there (1.3 million triangles at level 8, against 3.9 million for the hex fans). Each vertex passes its cell's values (elevation, temperature, rain, ice, wind, annual rain, surface slope), they interpolate across the triangle, and every pixel is coloured from them. The coastline is therefore the sea-level contour of the interpolated terrain, antialiased over about a pixel, so it is soft and never stair-stepped. The plan's version (blending finished colours across the three cells) left a triangle sawtooth along every coast, so values are blended instead, except biomes, which are categories and blend as colours. Relief shading uses a smooth normal from the interpolated slope, carried in a third data texture (`C`: slope east and north in m/km, annual rainfall) built from the climate's existing fine-grid slopes.
- **2026-12-03, developer mode (5.1), sprint 2.** Developer mode is a player setting (Options, or F3), saved in `user://settings.cfg`. It swaps in the hex-fan globe with crisp per-cell colours and facet relief (built only when first needed), sends the core's `SetDeveloperMode` command so the sliders span the engine's ranges, and shows the grid level, the sim's timings and the undo depth in the readouts. Tool runs ignore the player's settings file and use the defaults.
- **2026-12-03, one palette (5.1), sprint 2.** Every overlay colour lives in `scripts/palette.gd`. The globe shaders receive it as uniforms (`Palette.apply`) and the legends read the same constants, which ends the duplication between `globe.gdshader` and `hud.gd` noted in the sprint 1 report. Both globe shaders share their data access, colour rules and lighting through `globe_common.gdshaderinc`.
- **2026-12-03, readability targets (3.4), sprint 2.** The author asked for a climate slightly exaggerated for readability. Three targets are pinned as tests in both directions (`sim/tests/climate/readability_test.cpp`): behind a 4 km ridge in the westerlies the windward side gets 3 to 12 times the lee side's rain (measured 5.6); on a water world without tilt the driest 5-degree band is centred between 17.5° and 32.5° and gets at most a quarter of the equator's rain (measured 32.5°, 7%); and in the subtropics the sea off an east coast is 3 to 7 °C warmer than off a west coast (measured 4.4 °C). Only the last needed tuning. Facts first: at 30°N the sea off Florida is about 6 to 7 °C warmer than off California or Morocco. The gyre-current flux rose from 22 to 34 W/m², moving the model from 2.9 °C to 4.4 °C, still short of the real contrast. The default planet's annual mean did not move (15.7 °C), and the full habitability sweep still passes.
- **2026-12-03, review of the sprint 2 diff.** An adversarial review of the whole branch found one data-loss bug, now fixed and tested: a save requested just before the sim thread stopped (Save, then Quit to title within a tick) was dropped with the queue. `SimRunner::stop` now writes any queued saves after the thread joins. A suspected second risk, that `std::filesystem::rename` refuses to replace an existing file on Windows (breaking overwrites of a named slot and the third autosave rotation), was checked by a test and is cleared: libstdc++ replaces the target. Smaller fixes: a settings change no longer re-flashes the last status message, the pause menu frees its detached panel when the scene closes, and loading a slot reads the file once.
- **2026-12-03, the annual mode matches the seasons at high tilt (3.2, 3.4), after the sprint 2 review.** A diagnostic (`sim/tests/climate/annual_bias_test.cpp`, skipped by default) runs both modes on one planet and compares them band by band, with ice-albedo on and off, after 40 years of seasons. It showed the first comparison was itself unsettled: from a uniform 15 °C start the ocean takes years to settle (about 3.4 years for the whole planet), longer than the spin-up ran. Settled, the annual mode ran 1.3 °C warm on the default planet and 2.5 °C warm at 60° of tilt (level 5). Five causes, each fixed and measured:
  1. *The seasonal step relaxed with the tangent slope of the outgoing flux* at the current temperature. That flux is convex, so far from equilibrium the step cooled a surface too fast and warmed it too slowly; a polar ocean in a dark winter, far below its summer equilibrium and far above its winter one, ran 2.7 °C cold. The rate is now the secant slope, so the flux at the current temperature is exact. This was a seasonal-mode error, not an annual one.
  2. *The swing's radiation ignored water vapour.* The year's mean of ε(T) σ T⁴ with ε falling by w per kelvin loses w ⟨δ (T + δ)⁴⟩ = w (2 T³ A² + 1.5 T A⁴): a warm season is also a humid one. Without it, land with strong seasons radiated too much. With fixes 1 and 2, both modes agree within 0.01 °C globally and 0.1 °C in every band once ice-albedo is off.
  3. *Snow that lingers into spring keeps the ground white while the sun climbs,* which holds back the warm-up and keeps the snow longer still; the closed form, with one albedo for the year, missed it. Land whose year can reach the snow line now runs a model year of the seasonal mode's own land equations at the 24 sunlight samples: relaxation toward the moment's equilibrium under the moment's snow, and the snow rule. The first year settles the cycle and the second is measured. Its mean temperature, swing, mean cover and sunlit cover replace the closed form for those cells.
  4. *The land's model year sees the sea's seasons and the global mean's,* each a first harmonic. The sea lags the sun by nearly three months, so a cold spring sea keeps the coast cold. On a planet with most land in one hemisphere the global mean swings too (16.0 to 22.1 °C over the year at 60° of tilt).
  5. *The rain belts stood still.* The annual winds were the equinox pattern, but the rain belt follows the sun to 0.45 of its declination: 24° at 60° of tilt. The subtropics got a third of their seasonal rain, so less snow fell on them. The annual winds are now the year's mean of the seasonal patterns, from a latitude table cached per orbit. Rain answers rising air nonlinearly, so the year's mean rain factor is kept, not the mean rising motion.
  The spin-up now starts from the annual mode's equilibrium (six annual steps), then runs its seasons. Results at level 5 with 40 years of seasons: default planet 14.60 against 14.63 °C (was 15.21 against 13.93); 60° of tilt 17.20 against 16.95 °C (was 17.44 against 14.96). The worst band at 60° is snowy subtropical land, about 0.9 °C warm, where the annual mode still gets about a third less rain. Pinned by tests: the default planet within 0.4 °C (measured 0.04, one year after creation, level 6) and 60° of tilt within 0.6 °C (measured 0.25, level 5). Cost at level 8: a 1 million year per second tick went from 14.3 to 18.9 ms, and a seasonal one from 12.7 to 13.7 ms (the secant step's one extra flux evaluation; the flux at equilibrium comes free from its energy balance). The model year runs only on land that can see snow, in parallel, with no trigonometry per step.
- **2026-12-03, the thermostat recalibrated after the annual-mode fixes (3.7).** The default planet's settled annual mean moved from 15.7 to 15.45 °C, so the weathering reference follows it (15.45 °C). Over 10 million years at 1 million years per second its CO2 goes from 335.1 to 337.0 µbar, and its temperature stays between 15.19 and 15.46 °C. The e-folding time after an orbit nudge is 240,000 years.
- **2026-12-03, Cool moved again by the habitability test.** With the annual mode no longer running warm, and the spin-up settled, four of the 3,072 combinations started below 0 °C. All four had Steep tilt, the Cool orbit and the Very long year, on a small or Earth-sized, dry or Earth-like planet; the coldest started at −2.7 °C and all of them warmed past 0 °C within 5 million years. Measured on the 192 Steep-and-Cool combinations: Steep at 35° left one failure (−0.12 °C), Cool at a/D 1.015 left one (−0.09 °C), Very long year at 1.8 AU left three, and Cool at a/D 1.01 (2% less sunlight, was 4%) left none, the coldest starting at 3.35 °C. Cool is now a/D 1.01. It moved because the test failed; the test did not change.
- **2026-12-03, first life: the odds shown live, a first slice (roadmap 3), at the author's request.** The author asked how a player would know whether a change helps or hurts the chance of first life. `sim/life.h` turns the planet into odds, and the odds into a pace of prebiotic chemistry the HUD shows (design and screenshots in `docs/sprints/02-planet-you-can-shape/FIRST-LIFE.md`). Facts first:
  - **Liquid water** is the one thing every origin-of-life hypothesis needs.
  - **Two settings lead the field:** wet-dry pools on low land and coasts, which concentrate and join the building blocks (Darwin's "warm little pond"; Deamer and Damer 2017; Pearce et al. 2017), and alkaline hydrothermal vents on the sea floor, fed by the planet's inner heat (Russell, Martin and Lane).
  - **Temperature:** the chemistry is faster in warmer water, but RNA and peptides fall apart faster when it is hot.
  - **Timing:** Earth had oceans by about 4.4 billion years ago (zircons), and life by 4.1 to 3.7 billion years ago, so within a few hundred million years.
  
  The odds have five factors, each 0 to 1:
  - **Liquid water:** smoothstep of the liquid share of the sea, from 15% to 75%.
  - **Mild seas:** full for a liquid sea averaging 15 to 32 °C, falling to 0 at 0 and at 60 °C.
  - **Cradle coasts:** the length of low coast (cells within 200 m of sea level with a neighbour across the coastline, counted on both sides and halved), each stretch weighted by how open, wet and mild its sea is, over 400,000 km. Earth-like seeds 1 to 5 have 149,000 to 217,000 km on the play grid; the dry preset 258,000 and the water world 115,000. The test grid measures about 0.43 times as much (a coarser ruler).
  - **Deep-sea vents:** inner heat by size, full at Earth's radius and above and 0.74 at 0.8 Earth radii (smaller planets cool sooner; Mars). It needs a sea floor, and halves under a frozen sea.
  - **Steady climate:** a game rule, not a measured rate. It is 1 − 0.5 × smoothstep(1.5, 8 °C) of the global annual mean's range over the last 5 million years, so fiddling slows the chemistry and settling restores it.
  
  The pace is steady × (water × warmth × shores + 0.35 × vents) / (0.43 + 0.35): two routes that add, with 1 the Earth-like seeds' average. The HUD names the factor whose improvement would raise the pace most, and ice, then cold, come first. Two distortions:
  1. **Faster:** an Earth-like planet reaches first life in about 100 million years at pace 1 (the default planet: 88 million years). That is 3 to 7 times faster than Earth, so the chapter takes a minute or two at the top speed.
  2. **Deterministic:** the chemistry builds without chance, unlike real abiogenesis, so the player's tuning reads as a pace and not as luck.
  
  Life appears at the best cradle region's first low-coast cell when the shore route leads, or at the deepest liquid sea floor when the vents lead. The game pauses there and turns the view to it. Measured and dropped: scoring the planet's best 16 or 32 cradle regions instead of its total coast saturated on every planet, 0.87 to 0.98 even on a water world, because noise terrain already has dense, warm coastal pockets. Total coast is the honest measure, and one island barely moves it on an Earth-sized planet, so the HUD shows the coast in kilometres, with the change an edit made.
  
  Save version 3 adds the chemistry, and when and where life began; versions 1 and 2 load with none. The habitability sweep now also requires a settled pace of at least 0.25 on every combination, so first life is reachable everywhere. Cost at level 8: 0.3 ms a tick and 1.5 ms a terrain refresh.
- **2026-12-03, sprint 3: the living planet's display fields (art direction).** The playtest found the planet static. Three fields join the snapshot in a fourth half-float texture (D), all derived from state the climate already keeps, so saves are unchanged:
  - **Cloud cover** per coarse cell: 0.1 + 0.5 √(rain / 6 mm a day) + 0.2 × rising air + 0.25 × humidity², clamped to 0 to 1. Clouds do not feed back on the climate yet: they are a picture of where the air is wet and rising.
  - **Surface ocean current** (m/s): the year's mean wind drags the sea at 2.5% of its speed (real: about 3%), turned 30° by the spin (Ekman; the real surface value is 45°), plus the gyre boundary currents the climate already uses for heat, run poleward where warm and equatorward where cold, up to 0.9 m/s (the Gulf Stream: 1 to 2 m/s). Flow into a coast turns along it. None on a tidally locked planet, matching the heat model.
  - **Seasonal ice range:** half the gap between winter and summer cover, from the seasonal temperature swing the annual climate estimates. Zero in the seasonal mode.
- **2026-12-03, sprint 3: an illustrative day and year (a logged distortion).** At geological speeds the real day turns thousands of times a second and the terminator used to fade out, so the planet looked static. When the real day turns faster than 0.75 times a second, the view sweeps the day-night line once every 20 s; when the climate is annual or the real year passes in under 20 s, the sun's declination and the ice and snow follow an illustrative year of 60 s. The time bar says "day and seasons shown slowed". Paused, the sky holds still. Clouds and current streaks move with a view clock that runs while time does: clouds drift about 0.004 radians a second at 10 m/s, close to the real rate at 1 hour per second, and current streaks are exaggerated about 20 times. The night side in True colour is 3% of daylight in linear light (about a fifth once on screen); the data overlays keep 30% so they stay readable.
- **2026-12-03, sprint 3: the mini maps (art direction: data views as companions to the globe).** The core builds an equirectangular lookup once per grid (`build_map_lookup`, 512 × 256): for each pixel, the three cells of the smooth globe's triangle that holds it and their barycentric weights. A canvas shader reads the globe's own data textures and colours each pixel with the shared `overlay_colour`, so a map and the globe cannot disagree. The column sits on the right; the inspector moves left of it. Which maps show, and whether the column shows (Tab), are player settings. The wind map draws drifting streaks along the wind, as the clouds do on the globe.
- **2026-12-03, sprint 3: interface motion (at the author's request: "animate menus, buttons, sliders, and dropdowns").** One node, `scripts/ui/motion.gd` (`UiMotion`), added by the Game autoload, wires every button, slider and dropdown list as it enters the tree, so no screen opts in. Controls ease between states by exponential smoothing (about 110 ms; an interruption just retargets): background, border and text colour, a 0.965 dip while held, a brighter slider track while hovered. Dropdown lists drop 6 px and fade their rows over 150 ms on a background that is there at once. Panels open in 220 ms from 0.97 scale with cubic ease-out and close in 130 ms, also easing out so they answer on the input's frame. Sliders moved by the simulation (undo, presets) glide 220 ms with their readout. The map column fades toward the right edge and the inspector glides into the space. **Reduce motion** (Options) removes every change of size or place and shortens the fades; colour feedback stays. Measured: 16.7 ms mean frame time with the HUD at rest and while the menu opens (vsync at 60 Hz). Verified from frame captures (`--motion=<dir>`, `scripts/motion_capture.gd`, with the engine clock slowed to 0.2 so frames land on time) and two rounds of an independent motion review.
- **2026-12-03, sprint 3: runaways beyond the thermostat (design notes, "Losing").** `sim/fate.h` adds two tipping points the carbonate-silicate thermostat can't pull back from. Facts first: the real runaway greenhouse sets in past the Simpson-Nakajima limit (about 280 W/m² absorbed, roughly +30 K on Earth) and boils the oceans, whose hydrogen escapes to space; the real runaway freeze is ice albedo plus carbon dioxide frosting out on cold poles, which is how Mars lost its greenhouse. Three distortions, each chosen so a player can push an Earth-like planet over the edge within the game's reach:
  - **Water vapour forcing** of 3 × exp((T − 34)/4) W/m² above about 26 °C global mean (capped at 400). Its slope outruns the climate's restoring pull near 37 °C, so the point of no return emerges from the model. Measured on the default planet: two volcanic ages at once peak near 32 °C (first sign, then warning) and recover to 15 °C; three reach 34 °C and recover; four pass 40 °C and boil the oceans away.
  - **Water escape** to space of 60 × exp((T − 40)/5) m of global ocean per million years, from about 33 °C.
  - **A carbon dioxide frost cap**: the air holds at most CO2's frost pressure at a cold trap 110 K below the global mean (real polar nights on a snowball are about 60 K below). A planet frozen past about −15 °C can't build the greenhouse that would thaw it. Measured: 6% less sunlight settles at 0.6 °C with ice creeping (first sign) and holds; 9% less freezes through to −36 °C within a million years.
  - **Weathering needs liquid water**: it fades as the open sea falls below 15% of the ocean (frozen over or boiled away). This is also the real snowball escape route, which the frost cap blocks when it's cold enough.
  - **Stages** on the global annual mean and the liquid ocean share: first sign at 28 °C or 3 °C (or under half the sea open), warning at 32 °C or −6 °C (a quarter open), alarm at 35 °C or −15 °C (8% open, or CO2 frosting out), past the point of no return at 40 °C or −30 °C. A lost planet stays lost. The habitability sweep is unchanged and still passes: every preset combination's start is calm (warmest 24.3 °C).
  - **The game:** the first warning sign autosaves to a "Last safe point" slot; the alarm and the point of no return pause the game with a panel offering **Revert to last safe point**, also in the pause menu. Revert loads it paused.
- **2026-12-03, sprint 3: acts instead of the ocean slider.** The ocean level is no longer a setting in play (developer mode keeps the slider). The core keeps a water budget: comets and volcanic ages add water, a hot sky leaks it, and ice sheets lock it (land with an annual mean below −10 °C holds 1.8 km of ice; the change from the start moves the sea). The sea level follows the budget every tenth tick, divided by the ocean's share of the surface. **An icy comet** brings 25 m of global water (a real large comet brings centimetres: this stands for a swarm), a 140 km crater and a 20 W/m² warm pulse fading over 20,000 years. **A volcanic age** runs 3 million years at 15 times Earth's volcanic carbon dioxide (large igneous provinces briefly outgassed far more), adds 5 m of water per million years and raises a 700 km lava province; ages that overlap add up. Acts are commands, logged and replayed, but not undone: they are events in the world. Undo and settings now change only the fields they name, so the sea the simulation moved stays put. Save version 4 adds the fate state and the act command; versions 1 to 3 load with none.
- **2026-12-03, sprint 3: a bigger hand.** The playtest found the player's influence "felt small".
  - **Tools sized for the era:** at geological speeds a brush reaches up to 6,000 km (3,000 otherwise) and raise and lower move three times as much rock per stroke.
  - **The drag brush (D)** moves the land under it with the pointer: each cell takes the height found upstream along the move (the inverse rotation from the last pointer position to this one), at full weight over the inner 60% of the brush and fading to its edge, so a continent drifts as a block and the sea closes in behind. It is a brush stroke: logged, replayed and undone like the others (save version 4 records each stroke's start).
  - **The ripple:** when the player's edits pause for 1.6 s, a line above the overlay bar says what they caused (the odds of life as a ratio, the mean temperature, the cradle coast, the sea level), comparing the snapshot before the edits with the one after. Land whose annual rain moved by more than about a quarter glows teal (wetter) or amber (drier) for a few seconds, so a new rain shadow shows where it fell. The view only compares two published snapshots.
  - **Local wins count (first life):** the shores factor is now two independent chances, the total coast's and the best single cradle region's: 1 − (1 − coast) × (1 − 0.3 × best²). One perfect warm bay now counts alongside miles of average coast, and more coast still helps. Earth-like seeds 1 to 5 now average 0.60 on the play grid (0.43 before), so that is the pace's new reference; water worlds gain most (0.29 to 0.50). This answers the open "lever" question in the design notes with the author's sprint 3 direction; the weight is Connie's to tune.
- **2026-12-03, sprint 3: the moon-forming impact.** Facts first: the Moon is 1.23% of Earth's mass, now 60 Earth radii out; it came from a Mars-sized impactor (about 0.1 Earth masses) arriving near escape speed at about 45°; its tide is about 2.2 times the Sun's; it holds Earth's tilt steady, while Mars's wanders from 0 to 60°. In the game:
  - **Design the moon, the core works out the impact** (`design_moon`): the impactor is 8.1 times the moon's mass; its speed is escape speed scaled up for a farther or heavier moon; its angle is 45° + 18° × log2(distance / 60), clamped 15 to 75°. The impact leaves a day of 24 h × (mass / Moon)^0.3 × √(distance / 60), clamped 10 to 60 h (the spin after the early tides have braked it), and a tilt of 23.4° × √(mass / Moon) × angle / 45°, clamped 2 to 60°. An Earth-like design gives Earth's 24 h and 23.4°. The impact sets both, recentres the tuning band on them, and leaves a 1,200 km basin. Once per planet, and only before first life.
  - **Tides:** relative to the Moon's, mass / distance³. They fill tidal pools: the shores factor of first life grows by 20% per Moon's tide, up to two.
  - **A steady tilt:** a moon of at least half the Moon's mass holds the tilt; without one the tilt wanders up to ±8° about its setting, in two seeded swings of 4.1 and 9.7 million years, in whole degrees so the climate's annual sunlight cache isn't rebuilt every tick (a distortion: Mars's tilt wanders further and chaotically). A new planet starts at its chosen tilt. `WorldConfig::start_moon` gives tests and tools an Earth-like moon with no impact; the thermostat tests use it, since they measure the thermostat, not the wander.
  - **Left out:** the impact's heat. It melted the real crust into a magma ocean; in the game a 40 W/m² pulse tipped the barren planet into the runaway greenhouse, so the impact brings none. The moon's slow lengthening of the day is not modelled yet.
  - **The view** draws the moon at a compressed distance (2.3 to 3.8 planet radii), sized by the cube root of its mass, on an illustrative 45-second month, and plays the impact: the impactor sweeps in at its angle, a flash, debris thrown out to the moon's orbit, the moon gathering from it.
  - Within each step the sea now follows its water and the coasts are redrawn before the odds of life are read, and the history is recorded first, so a reloaded planet reads exactly the odds the running one did (the tilt wander exposed the old order).
