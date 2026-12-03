# Sprint 1 plan: the vertical slice

Working plan for [01-vertical-slice.md](01-vertical-slice.md). Updated as phases finish.

## Shape of the build

```
sim/core/include/societas/
  util/      vec3, rng, noise, half-float, binary io
  grid/      HexGrid (icosahedral hex-sphere), GridMapping (level to level)
  planet/    PlanetParams, derived physics (gravity, mass, escape velocity)
  orbit/     Kepler solver, sun direction, insolation
  atmosphere/ gas table, partial pressures, greenhouse forcing
  terrain/   elevation field, seeded generator, template sampler, brushes
  climate/   rules-based climate on a coarse "climate grid", downscaled to the display grid
  sim/       Simulation (state, commands, clock, layer scheduler, save/load),
             SimRunner (own thread, immutable snapshots), Snapshot, GlobeMesh
sim/bindings/  SimCore: thin GDExtension wrapper over SimRunner
game/          globe scene, shader, camera, UI, smoke test, benchmark, screenshots
tools/         common.ps1 (Godot + SCons lookup), run-demo, smoke-test, benchmark,
               screenshots, make_templates.py
```

Key choices (each is logged in the technical design decision log):

- Climate runs on a coarser grid (display level minus 2: level 6 for Earth, about 110 km cells) so large-scale transport converges in a few iterations, then is downscaled to the display grid with fine elevation (lapse rate, snow line, coastlines, windward rain).
- Temperature is a two-surface (land and ocean) energy balance with grey-body cooling, Budyko-style heat transport toward the global mean, exact exponential relaxation by heat capacity, and named contributions for `explain`.
- Rendering: one mesh of hex-cell fans, shared corner vertices, cell id carried as a flat varying from the fan centre; elevation and overlay data come from two half-float data textures updated from snapshots. Overlays switch by shader uniform.
- Fixed 30 Hz sim tick with a fixed dt per speed setting; commands are applied and recorded at tick boundaries, so replay is exact.

## Phases

| Phase | Content | Status |
| --- | --- | --- |
| 1 | Grid module and tests, greeting removed | in progress |
| 2 | Planet parameters, orbit, insolation, atmosphere | pending |
| 3 | Terrain: blank, seeded, templates; brushes; command log; save/load | pending |
| 4 | Climate: temperature, winds, moisture, currents, ice, biomes, explain, runner thread | pending |
| 5 | Bindings, globe rendering, camera, overlays, smoke test | pending |
| 6 | Interactive demo UI | pending |
| 7 | Benchmark, screenshots, review, docs, report, PR | pending |

Each phase ends with tests passing, the extension building, a commit and a push.
