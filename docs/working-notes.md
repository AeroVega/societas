# Working notes

Traps that have each cost someone a wasted round of work, for anyone changing or testing the game, whichever tools they use. The commands themselves are in [Architecture](architecture.md#building-and-testing). Add a note when something surprising cost real time and the code cannot show it; correct or delete a note that is no longer true.

## Editing files on Windows

- Python is `py -3.12`. Plain `python` opens the Microsoft Store.
- The repository uses LF line endings. In Python, open files with `newline=''` for both reading and writing, or every line ending changes. To repair them, replace `\r\n` in binary mode, by file extension: a loop over all changed files once corrupted the binary save fixture.
- Never read and rewrite a source file through Windows PowerShell. `Get-Content` misreads UTF-8 without a BOM (`°` becomes `Â°`) and `Set-Content -Encoding utf8` adds a BOM.
- A Python patch in a Git Bash heredoc can turn `\n` inside a string into a real line break and damage non-ASCII text. Use an edit tool, or write the script to a file first.
- `$TEMP` is shared by every session on the machine. Keep scripts in a folder of your own.

## Building

- Plain `scons` picks MSVC and fails: pass `platform=windows use_mingw=yes`, or use `tools/build.ps1`.
- Local builds share `%LOCALAPPDATA%\societas\scons_cache` across worktrees via `SCONS_CACHE` (set `SOCIETAS_NO_CACHE=1` or `SCONS_CACHE=""` to opt out). `Invoke-SCons` and `tools/native-tests.ps1` reduce default parallelism when another build, test or Godot process is active; set `SOCIETAS_JOBS` or pass `-Workers` to override.
- Local windowed captures and benchmarks (`benchmark.ps1`, `screenshots.ps1`, `settlement-shots.ps1`, `review-kit.ps1`, `flash-check.ps1`) wait on a kernel-managed GPU lock (`Local\SocietasGpuLock`) so concurrent agents do not skew frame timings. Pass `-NoGpuLock` or set `SOCIETAS_NO_GPU_LOCK=1` to bypass.
- The `tests` target does not rebuild the extension. If Godot says a newly bound function is not found, build the extension as well.
- Do not pipe a build into `head`: it kills the build and leaves the old DLL in place.
- A running game or flow test locks `game/bin/*.dll` ("Access is denied"). Check the command line of a Godot process before stopping it: it may be another session's.
- After adding or merging a script with a `class_name`, run Godot once with `--headless --path game --import`, or the class is not found. A new worktree needs this before any windowed run.
- After rebuilding a model (`.glb`), import it the same way before you take a picture: a game or scene started from the command line goes on showing the old import, without a word.
- Give Godot the `game` folder as `--path`. With the repository root it opens no project and hangs.
- A new sound (`.ogg`, `.wav`) needs two runs of `--import` before a script that preloads it compiles: the first one meets the script before the sound.
- `export-playtest.ps1 -NoBuild` refuses when `tests_checked` was built after the DLL, since it counts object files as sources.

## Native tests

- Run them from the repository root. A running `sim_tests.exe` locks itself; copy it to run it while you build.
- doctest splits `-tc` at commas, so a test name with a comma matches nothing and still reports success. Use a prefix and `*`, or escape the comma. In `-sf`, use a backslash: `-sf="*\land_test.cpp"`.
- A failed `REQUIRE` ends the process, so later tests in that part did not run.
- A timing check over its limit prints `INCONCLUSIVE`, and does not fail, when other programs used over half the processor. That is not a pass: run `build/sim_tests.exe -ts=timed` again on a quiet machine. CI and `SOCIETAS_STRICT_PERF=1` always fail it.
- To predict CI times, limit the parent shell to four cores (`ProcessorAffinity = 0xF`).

## Godot tests and scripts

- Several Godot test runs can share the machine, but start them about 10 seconds apart: starting together on one `game` folder, they clash over the copy of the DLL. Checks with short waits can still fail on a busy machine, so run the stage alone before suspecting the change.
- Without a screen a frame lasts a millisecond or less, so what goes wrong between two frames of a real game does not show. Set `Engine.max_fps` for a check of that kind, as the struck stone's in `audio_test.gd` does.
- A headless window is 64 × 64 px. Layout checks need a fixed reference height, and small animals are too few pixels tall to be put on the land: set `root.size` first.
- Held keys and drags move the camera by frame time, so on a slow machine a later check can start hundreds of kilometres away. Set `Engine.max_fps = 10` around the section to reproduce it, and send the camera to a known place before a check that depends on where it is.
- A script run with `--script` cannot name the `Game` autoload, or a class that uses it, when it compiles. Use `root.get_node("Game")`. A script error can hang Godot instead of ending it: give every run a time limit.
- Building scenes on a worker thread sometimes waits for the renderer, which answers from the main thread. A test that waits for the worker must let frames go by (`is_group_task_completed` in a loop with `await process_frame`); one that blocks the main thread hangs for good.
- `--write-movie` gives the same film every time, but a scripted run has no sound of its own (`game.gd` leaves the soundscape out when it gets arguments): add `--check-audio` after the `--`, and check with `ffmpeg -af volumedetect` that it is there. It runs three to eight times slower than the clock. A limit in real seconds must allow for that (`planet_tour.gd` does).
- `society_view.sync` runs only on a new snapshot, so never while paused. After loading a paused save, call it before taking a picture. Developer switches reach a paused core through `main.playtest.sync_core()`.
- `rig.frame()` puts the long lens back to normal. Set `rig.lens` after it, not before.
- Project a point on the ground with `rig.surface_at(dir)`, not the bare direction, or it lands hundreds of pixels off.
- A test that waits a fixed number of steps for something the game is allowed to wait for passes until the machine is a little slower. Work its time limit out from the constant the game uses (the look back in `flow_test.gd` and `LifeJourney.GROWN_MS`).

## Changing the simulation

- **Saves:** raising `kSaveVersion` makes the flow test fail in its first-life checks, because `sim/tests/data/near_life_level4.societas` is refused. Rewrite it with `build/sim_tests.exe -tc="write the near-life fixture" --no-skip`. A merge that takes in another branch's save version conflicts on this fixture (an LFS pointer, so the conflict is in the pointer's oid): take either side, then rewrite it after the merge.
- **Two branches, two save versions:** when a merge brings in a version that the branch also bumped, write both parts in version order in `save_appendix` and load them in the same order. A branch that refuses the other version in words must drop that refusal once the other is merged, or its own worlds stop loading there.
- **The start of history:** the hardship survey reads lakes, rivers and salt, and its difficulty sets when people arrive. A change to `Drainage` or the salt rule therefore gives every seed a different world. Add new hydrology as derived data.
- **`settlement-shots.ps1` can draw no ground:** on a fresh seed-3 world grown to years 600 and 1750 its pictures had a black or blank blue-grey planet, on main as well, while the play view (`--tour=` with a `load` step) drew the same save correctly. Cause not found; check a picture against the play view before reading a fault into it.
- **Rivers come out of the land:** new ground is carved by `terrain/fluvial.cpp` and drained by `hydrology/drainage.cpp`, and there is one rule for every world. Towns stand on their rivers, so a change that moves water under a saved world must raise `kOldestSaveVersion` with `kSaveVersion`, and it re-times every seed's history (next note but one). Old saves are refused in words; nobody's file is deleted.
- **Look at the rivers, do not trust one number:** `drainage maps` (a skipped test) and `tools/drainage-maps.py` draw whole planets with parallel, straight, sinuous, density and lake-string figures. A carving change that lowered every figure but lake strings left the rivers as chains of thin angular lakes: a hollow keeps its rim only while its catchment cannot silt it up (`kSiltRatio`).
- **A forecast must run the order's own code:** `sim/process_preview.cpp` shows what an order would do to the water. It and the order share `shape_seed`, `canonical_path`, `canonical_area` and `river_node`; a tool that changes ground or guides any other way shows one river and makes another. `guided_water_test.cpp` compares them exactly.
- **Judge meanders from straight above:** a tilted view (`view` tilt below 90) makes ordinary bends look like a coil, and synthetic reaches with straight ends (`courses::course` in a test) never show the braids and crossings that real junctions make. River nodes are shifted off their cell centres, so two can lie a few kilometres apart.
- **A cut river bed stays above the sea until its mouth:** a floor that dips under sea level inland lets a sawtooth inlet flood the whole channel.
- **Small streams carry the shape of a basin:** fading the thinnest ribbons in `river_water.gdshaderinc` hid the tributaries at about 500 km of height, so a branching river read as one line.
- **Pinned histories move with the ground:** tests that name a village, a season or a count break on any terrain change. Search for the new one with a temporary `doctest::skip()` case rather than loosening the check, and remember that a failed `REQUIRE` stops the whole test program (no exceptions), so the cases after it have not run: leave it out with `-tce` to see them. `tools/native-tests.ps1` runs the program as last built.
- **Pinned openings:** several tests in `society_test.cpp` and `memory_test.cpp` follow seed 1's opening exactly, so any change to early food, sowing or founding breaks them in confusing ways. Print each group's way, home, population and stores every season on both builds: the first season that differs names the cause.
- **One seed's final population is noisy:** a 0.1% loss to one village, once, moves seed 1's population at year 600 by up to 20%, because early growth compounds. To judge a rule against a population budget, run several seeds, repeat each with a tiny nudge, and compare with a baseline nudged the same way. A harm that falls on a young village must be far smaller than one that looks fair on a great people (great storms first cut seed 1 by two thirds).
- **Derived values:** `Group::herd`, `crop` and `fibre` are not saved. Anything read every season must come from saved state, or a loaded world continues differently.
- **The technology web is data:** `sim/core/data/technology.toml`, checked and turned into C++ by `tools/webgen.py` at every build. Keep its entries in the order of `culture::Practice` and add new ones at the end, or old saves read one practice as another. Working a thing out takes generations, so a scenario test must give the village its earlier work (`nearly` in `culture_test.cpp`), not wait 40 years. To compare worlds, compare what regions know *and* use: slower learning alone changes both.
- **Adding an entry to the web:** put it at the end of the enum and the data. The village and people blocks in a save stay at `kOldPractices`; `save_web` and `load_web` write the rest by id. Entries for people who gather need `roams`, because settled gatherers hardly exist before year 450 and farming feeds about a hundred times more: a push that depends on the share of fish in a farmer's food almost never acts.
- **Holding a peace in a test:** a year of pressing land disputes is enough to start a war, so set the peace again each season and not each year.
- **Voices** added outside `chronicles.cpp` must count against `chronicles::kPerSeason`.
- **Changed planets in a test:** `Command::of(CommandType::SetDeveloperMode)` turns developer mode *off*, and a `set_params` sent then is ignored without a word. Use `Command::set_developer_mode(true)`, and `step()` some hundred times so the climate comes round before reading `storm_job()`.
- **Commands:** a new `CommandType` is refused once the planet is locked unless `Simulation::canonical` excepts it, and it then does nothing, silently.
- **Sites and rivers:** a place's site is chosen against the rivers drawn at that moment and then kept, while a river's width drifts with the climate. A site worked out again later can lie 100 m off. Compare only sites chosen against the same river mask.
- **Threads:** the worker pool in `parallel.cpp` is deliberately never destroyed. Joining its threads while the DLL unloads deadlocked Godot at exit.
- **A rare crash on leaving a world (open):** on GitHub's machine the opening test has twice died with heap corruption (-1073740940, 0xC0000374) while a running world was left for the title: runs 51762972680 (#116) and 51855156998 (#119), 2 of the last 200 or so. Both passed on a rerun. It did not happen here in 16 rounds of save, leave and load on 4 cores each, nor in 3 rounds under Windows' debug heap, so it is probably a race. The cause is not known.
- **A rare crash while the close views are built (open):** the flow test can die with -1073741819 (0xC0000005) or -1073740940 (0xC0000374) right after "each of the 28 plays is chosen", as on GitHub in run 52069660218 (#125). It is older than that branch: fresh headless runs that boot, load the models and build all 28 scenes at once on the worker threads died in 1 of 56 on `main` at `9f320cfb` and in 4 of 121 on #125, with the fault at the same place inside Godot 4.8 (offset 0x397a829). Building them again and again in one process (about 160 rounds) never did it, so look at what the first build does. The dummy renderer's own lists are safe to use from several threads. The game itself builds one scene at a time. It may be the same fault as the one above.
- **Ways:** `SocietyWorld::search` wades across inlets and `trade_search` does not. Compare days only between ways found by the same one.
- **Directions:** Godot's (x, y, z) is the core's (x, -z, y). A direction copied from a script's output into a native test points somewhere else.
- **Odds measured on small test worlds are wrong.** Rainfall, deserts and ice depend on the climate's grid. Legendary beasts tuned on climate level 4 came out six times too common, or almost never, on the game's own planets. Measure anything that depends on how much of a biome there is with `grid_level` and `climate_level` at −1.
- The yearly sea temperature has two humps: seas under winter ice average below −10 °C and open seas above 2 °C, with little between. A habitat band inside that gap (−2 to 2 °C) gave a beast no home on any of 64 worlds. Print the spread of the field before choosing a band.
- A beast placed in the nearest country to the first people is usually thousands of kilometres from them, and nothing happens between them for centuries. To watch the Archnid hunt, use `LEGENDS_SEED=13` (or 2, or 16) with `legends: one kind beside a people`.
- **Species of animals** are saved by their row in `wildlife_species.cpp`: add rows only at the end. `Table` (what each district could carry) is derived, so a change to a species reaches old worlds at once; how many there are is saved.
- **A test that waits for a story** ("by year 800") moves with any change to food. Look for the event later in the same run before suspecting its cause.
- **Seeds:** seed 1 stays one people until voyages part it, around year 1250. Use seed 22 for work on several peoples. Check the count first: on commit `90c1b2e`, run without a player on the default presets, seed 22 was still one people at year 1300 and seed 7 had six by year 900.
- **The view still affects population pace:** phase 3 mended off-screen learning, parting, contact, living kinds, and band settling so unwatched regions develop practices and peoples alike (on seed 7 at year 800, 14% roads and 4 peoples off screen vs 45% and 6 watched, compared to 0% roads and 1 people before). Because `aggregate_harvest` pools food regionally without trade links and `settle_in_aggregate` skips band-stage mortality, unwatched regions still expand faster in population; compare worlds with the same view.
- **Newly founded farming colonies start as foraging bands (`found_group`):** any rule in `survival_finish` that keeps foraging villages from farming when they use `roams = true` practices (`weirs`, `tended_wild`) must check `!(g.tamed & kFood)` before blocking on `y.forage >= n * 1.5`, or farming splits get trapped as foraging villages during their pioneer years.
- **Geological ore provinces (`ore_rule`):** from save version 60, `WorldConfig::ore_rule = 1` generates smooth provinces, bog iron in wet lowlands, truly scarce rare clusters (`tin`, `gold`, `obsidian`, `lodestone`), and finite deposits that deepen and run dry (`Society::ore_drawn`). Pre-v60 saves load with `ore_rule = 0` (the legacy 155 km cube hash). `GroupEconomy::save/load` keeps `kOldKinds = 16`; goods from index 16 onward (`kTin`, `kObsidian`, `kLodestone`) and middleman `transit` are saved sparsely in `save_phase4`/`load_phase4` so v51–v59 saves keep loading.

## Comparing two builds

- Use a detached worktree of the base commit, load the same paused save in both, and give both the same DLL when only scripts changed.
- A new planet runs for a moment that depends on the machine before a script can pause it, so two fresh worlds differ. Many apparent regressions were this.
- The late benchmark segments run on a world aged by the earlier ones. Check a difference there with `tools/benchmark.ps1 -Only <segment>`.
- The first run after a shader change is slow while pipelines are built. Run it again before comparing. Alternate the two builds: background load moves results by 20 to 30%.
- For a simulation change meant to keep history identical, write a save at the same year from both builds and compare the bytes.
- Look at the other sessions' work before timing anything: a render or a benchmark elsewhere on the machine spoils both results. The graphics card also changes its clock between runs by up to 50%, so one run of each build proves nothing.
- Time simulation speed on one save opened by both builds, the builds by turns (A, B, B, A) in one sitting. Two worlds grown apart have different numbers of places, and timings from different hours once showed a branch 25% faster that was 12% slower.
- To find what costs time in the simulation, use the "where a saved world" test and `tools/profile-samples.py`. The normal binary is stripped: link a copy without `-s` to get function names, which also resolves a crash address from the Windows event log.

## Drawing and first-run stalls

- A player's first run freezes when the graphics driver builds pipelines at first draw. Later runs hide it, because the driver keeps them. To reproduce it, add a random no-op to each shader's `fragment()` in a copy of the game, and watch `Performance.PIPELINE_COMPILATIONS_DRAW`.
- `PIPELINE_COMPILATIONS_DRAW` at 0 does not prove a smooth first run. A thing first drawn in sunlight with shadows gets pipelines of its own (the last number of the `pipelines` column), and the driver can hold the frame for a second or two while it builds them. Read the frame times too, and draw such a thing once behind the title (`Backstage.SUNLIT`).
- To find what a long frame first draws, print each `GeometryInstance3D` that has just become visible in the frames before it. It named the waterfalls in one run, after two wrong guesses.
- `RenderingServer.directional_soft_shadow_filter_set_quality` drops every built pipeline, even for an unchanged value.
- A material with `ALPHA_ANTIALIASING_EDGE` is drawn after the air pass and ignores haze.
- In a canvas shader, `COLOR` already holds the texture.
- Close-up models and terrain are drawn about an anchor. Code that reads their buffers must add the node's position or the chunk's centre.
- On wide terrain tiles, the height in `CUSTOM0.w` only places the waterline. Displace from the mesh vertex.
- Look at a change to the land in a dry world as well as a green one. The year-417 save is forest from coast to coast, and a ring round the camera showed only on seed 1's savanna.
- Chronicles caps the speed at 1 week/s, silently. A script that asks for more films almost nothing: `settlement_shots.gd`, `_uncap`.
- The sea reflects `env.background_color`. To colour the empty sky behind the land, use the horizon dome (`Globe._show_horizon`) and leave that colour alone.
- A lake seen from 260 to 700 km is drawn by `paint_lake`, not `apply_lake_surface`.
- A jump in a zoom is one frame long, so no still picture shows it. Film the zoom (`"film"` in a views file) and compare each picture with the one before: a change over 1.5 times its neighbours is a jump. That found two that everyone had flown past.
- When time speeds up, the first snapshot can be most of a year ahead of the last. Ease from what is on the screen, never from the new snapshot.
- An event that stops time sends a paused snapshot, so "if paused, do it now" also runs in the middle of play and holds up a frame. Keep it for edits and new views (`trade_view.gd`, `sync`).
- The farmed share of a district reaches the shaders up to 1.5 seconds before the layout of its fields. A rule that paints fields must need both.
- Texture D's red channel holds two cloud covers, the one it eases from and the one it eases to (`SimCore::ease_seasons`). Read it only through `clouds.gdshader`, and the ice only through `season_ice`.
- Look at a change to the picture on Low and Medium as well as High, and from 0.2 to 0.4 planet radii up, where many faults show only there.
- A pass from the flash check is not "nothing blinks": the rule allows three a second. Read its `swing` column. A snowfield that switched every year at 200 to 700 km showed there as 25% and passed.
- `season_cos` follows an illustrative year whenever time runs fast, with people on the land too. Nothing that shows the real season may use it.
- Models marked `waterside` bring a flat patch of water (`water()` in `structures_work.py`). It pokes out of a river that falls, and sinking the model drowns the model too. `SceneryAssets._without_water` drops the patch: add a model there when the game sets it on its own water.
- A flash check counts camera movement as flashing. Let a flight finish before measuring.
- A dark tint over a black field bands: an 8-bit gradient of near-black colour shows one-level steps as bars on black. Keep such a layer hidden until the field it darkens is lit (`title.gd` does this for the shade).
- A mark drawn flat on the sea or the ground (a wake, a track) loses to the surface's own depth close up. Pull it at least 3 m toward the camera in the vertex shader (`water_mark.gdshader`).
- To measure distance to a drawn animal, compare its `global_position` with `rig.camera.global_position`. Both use the floating origin. `rig.eye()` adds the origin back and belongs with planet coordinates (`BeastView.call_near`).
- In a film, `tree.process_frame` runs before the play scene sets its shader parameters. To pose an animal for just that frame, wait for `RenderingServer.frame_pre_draw` and then set the parameter (`beast_shots.gd`, `_film_of`).
- Close up, fine relief can stand above the sea where `ground_height_m` and `land_samples` both say 30 to 40 m of water, and a sea animal set there is hidden under dry ground. A depth of 50 m drew as water (`beast_shots.gd`, `_bay`, checked at one spot).
- A capture taken as soon as the ground has loaded shows no trees: scenery is planted by later tasks. Wait for `scenery._pending` as well (`beast_shots.gd`, `_settle`).
- The sea and land nobody has charted are washed toward parchment (`region_haze`). A model in that water needs the same wash (`Globe.haze_at`), or it looks pasted on.
- A beast's vertex colours look much darker, and pale ones warmer, in the game than in Blender's Workbench. Judge colour from `tools/beast-shots.ps1`, and do not bake open sky into a thin pale crest. A painted ring needs at least two mesh vertices across it or it breaks up.
- A GDScript lambda gets its own copy of a packed array it captures, so appends inside it are lost. Collect into plain `Array`s and pack at the end (`beast_view.gd`, `_slabs`).
- The play camera cannot look low over anything close: near the ground it is lifted (33° above the horizon at 115 m), and nothing within about 70 m of it is drawn (`MIN_NEAR`). For a low picture use the film camera, `rig.drive`, stand farther off and narrow the lens (`beast_shots.gd`, `_low`).
- Snow or ice facing away from a low sun is lit only by the blue sky and draws navy. `beast.gdshader` gives the broken ice (`kind` 10) some light of its own on those faces.
- To stand something on the ground, take the close surface only over known land; elsewhere the coarse one is what is drawn. Relief is drawn 12 times its height, so measure a distance to the camera with the drawn radius.
- `RiverMaskMirror` holds rivers that are not drawn: reaches through a lake, and the end of a reach past its mouth (`NearestDirHit::past`, 1 where nothing of it is left). Waders first stood in dry grass there.
- Lake ice begins to show at about 0.06 of cover, long before a shader's word for "frozen".
- What the snapshot of one planet worked out must not be drawn on the next. After a load, the river beds and lakes of the world before stood in the new land as spikes and pits for a second or two. Compare `Snapshot::planet_serial` before you use a kept result (`SimCore::drop_rivers_of_another_planet`).
- Look up what grows at a place with `cell_info`, not from a chapter's `habitat`: that one names what the chapter is about, and the land drawn at the spot can be another biome. Volcanoes a player sets in the ages burn out when the age closes, so dark ground must ask for cold ones too (`LifeSetting`, `lava_km`).
- Transparent things are sorted by the middle of each one, so a sheet of water that reaches the horizon can be drawn over steam that rises from it. Give the water a lower `render_priority` than what stands on it (`LifeScene.mat`).
- A choice made by a seed alone can give two worlds the same picture. Let what the world is like decide first, and leave the seed what is left (`LifeCasting.PLAYS`, `LifeScene._one_of`).
- Drawing that is transparent (plumes, foliage edges) gets no haze from the air pass. In thick air a far column then floats in front of the horizon: fade it in its own shader (`plume.gdshader`).
- Anything the player watches change must follow the frame's `delta`, not `Time.get_ticks_msec()`. A film written frame by frame runs several times slower than the clock, so a change timed by the clock is over in a few of its frames and looks like a fault that is not there (or hides one that is).
- The sun's own view runs the same vertex shader as the camera's. A vertex moved only to win the depth test must stay where it is there (`PROJECTION_MATRIX[3][3]` is 0 for the camera and 1 for the sun), or it throws a shadow over the ground (`region_body.gdshaderinc`, `tiles_in`).
- To find flicker in a flight, compare every frame of a 60 fps film with its neighbours, then look at the ones that differ. A grid at two pictures a second shows none of it.
- `clear()` in a view that places things on workers must not wait for them, or the picture stops. Give each request a number for its lot, and leave out what comes back from an older one (`scenery_view.gd`, `grove_view.gd`).
- `Mesh.surface_get_arrays` reads the mesh back from the graphics card and stops the main thread, 100 to 400 ms for a wood's groves. Keep what a mesh was made from, or make what is built out of it behind the title (`GroveView.make_next`, `backstage.gd`).
- While a flight is on its way, `region_view.ahead` says where the camera will be over the next 5 s. Lay out there whatever must be ready on arrival, on a worker, as `_update_river_window` does for the rivers' window. It is empty when nothing flies by itself.
- `--ui-shot` skips the title's splash. To capture the splash, launch the game with no arguments and grab the screen during the splash.
- Calling `ShaderMaterial.set_shader_parameter` with the same `Texture2D` object still triggers Vulkan descriptor-set rebuilds across active surface materials (12–16 ms `fscpu+vrcpu` stalls). Guard texture bindings by object identity (`is_same` or `get_instance_id`), and bucket-quantize dynamic texture heights (`farm_layout`) so `ImageTexture.update()` stays in-place.
- Reading `MultiMesh.buffer` on Vulkan stalls the GPU pipeline for a synchronous VRAM-to-CPU readback (30+ ms across active scenery nodes). Because `world_root.position = -u_world_origin`, existing nodes keep their exact planet-space `MODEL_MATRIX` across floating-origin crossings while sliced CPU-side rebuilds re-anchor them.
- Never destroy old `river_sphere_` or `river_mask_` while holding `SimCore::spatial_mu_`: freeing them under the lock stalls `fetch_snapshot()` (`drop_rivers_of_another_planet`) on the main thread for 35–48 ms. Swap them into locals and let them drop after the lock is released.
- Keep `SimCore::get_smooth_tiles()` at 40 tiles (not 20): coarser globe tiles reduce frustum, horizon, and `RegionView` `tile_cover` occlusion culling granularity, adding ~140k–260k primitives/frame (+0.10–0.19 ms GPU) across Part 2 views.
- Keep the number of `ShaderMaterial`s registered in `Globe._extra` (`add_surface_material`) tight: per-frame `_set_surface()` uniform writes (`sun_dir`, etc.) dirty every registered material in Godot's `RenderingServer` even when zero meshes using them are visible (6 extra `scenery_far` materials added ~0.09–0.11 ms `render_cpu_ms` every frame).
- `Mesh.ARRAY_CUSTOM_RG_HALF` requires a `PackedByteArray` of raw IEEE-754 half-floats (4 bytes/vertex), not a `PackedFloat32Array`; passing floats makes `ArrayMesh.add_surface_from_arrays()` fail with `ERR_INVALID_PARAMETER`. Keep terrain tile custom attributes compact (`RG_HALF` + `COLOR` = +8 B/vert instead of +20 B/vert) and cache per-node `set_instance_shader_parameter("tile_morph", ...)` in `RegionView` so tile-set changes do not dirty every active `MeshInstance3D`.
- **Fine volume noise repeats in a small region:** sampling `cloud_volume` at high frequency shows a lattice. Sample it slantwise (`slant()` in `sky_storms.gdshaderinc`) and warp the place first.
- **A loop over a borrowed temporary:** `for (x : cache.get(k)->list)` lets go of the shared pointer before the body runs (C++17), so another thread's eviction frees the list under the loop. It crashed the game once in two runs at 30 years a second. `storms::SeasonRef` refuses to compile that way; do the same for any new cache. To name the function of a crash offset from the Windows event log, link the extension again without `-s` and use `addr2line`.
- **`state["params"]` moves by itself:** the sea level follows ice and water while time runs. To see a change made by the player, compare `undo_count`, `redo_count` and `main.last_edit_ms`.
- **An answer worked out off the main thread can always be stale.** In the designing half the storms are made anew every other second. A view that waits for an answer to the newest key never finishes on a computer that takes longer than that (it did not on GitHub's). To try it at home, put `OS.delay_msec` in the worker *after* the snapshot is read.
- **What a map draws over the planet must not look like land.** A sandy, translucent forecast cone read as a storm cut off in a straight line. It is blue with an outline now.
- **Flash checks and the world they look at:** `flash-check.ps1 -Scenes lightning` on another save than the default needs that save's own views, for seed 22 at year 400 `-Views tools/storm-flash-views.json -Only under_storm`. Otherwise it watches a place without a storm.
- **Fast flights fail the flash check without any weather.** The game's three-second flight from orbit to the ground measures about 9 flashes a second on `main` too. Film a descent over 24 s or more, and compare with `main` before blaming a shader.
- A tour's `sun` stays until a `"sun": null` step, and its `clean` step also hides the markers of the climate and weather layer.
- **Two lists of speeds:** `SimCore.speed_values()` holds Part 1's. In Part 2 the same index means another speed, so a tour's `run_years` there ran at an hour a second, hit its 120 s limit each time and held the GPU lock for minutes. Read `state["speed_values"]`, which follows the part being played.
- **Cloud that looks like brushed hair** came from noise drawn out across the bands and from domain warps steep enough to fold it. Build cloud from cells of one width every way, stretch only the broad arrangement (3:1 at most), and keep a warp's amplitude times its frequency times about 5 under 0.3.
- A step toward the sun measured on the ground is too short to light features measured in a storm's radii on a great storm: the eye wall and swells use their own step.
- **A turning pattern can flash:** storm bands turning once in two storm days swept filaments past four times a second at a day a second, and `flash-check.ps1` failed with no lightning on. `weather_view.gd` caps the drawn turning (`MAX_TURN`). Check moving, high-contrast patterns at speed 3 (`-Speeds "1,3"`) too.
- **Storms are drawn on the sky's clock** (`weather_years`, `ViewClock`), not the world's. After a jump in time the new storms fade in: a tour needs a few seconds' `wait` before a picture, or a strong storm shows at strength 0. Speed index 1 is a minute a second; a day a second is 3.
- A shape that reaches past a storm's radius (`storm_dry_slot`) must end inside `REACH` in `weather_view.gd`, or the patch lists cut it off in straight lines.
- While time runs, the sun is the world's own and a view's `sun=` is lost: a night view for the flash check must look at a place that is in the night in the save.
- A tour can only tidally lock a planet in developer mode with the developer engine ranges on (the `developer` step). Without them the parameter is ignored without a word.
- A tour `undo` after time has run did not take back a cast: the cast stays in `society.events`. Capture two casts at one place in separate runs, or read the events before trusting the second.
- Storms run on `main.weather_view.frame.years` (planet years; in the First Light half it is the era's years). `main.state.time_years` there is Earth's age and stands still, so wait on the storms' clock there (the planet tour's `to_year`).
- A tour that fails with a missing key from the simulation (`speed_values`) after a merge is running an old extension: rebuild first.
- A camera tour's `distance` is the view distance in globe radii, not the height: at the automatic tilt 0.0063 is about 12 km up, 0.047 about 155 km, 0.31 about 2,000 km.
- To judge a change of height for jumps, film a `fly` and compare the whole picture's mean brightness frame by frame. Several fades that each look gentle can add up inside the few kilometres the flight crosses fastest, so give them long ramps in the logarithm of the height.
- GPU times from the tour mean nothing with vsync on: pass `--disable-vsync`.
- `tools/settlement-shots.ps1` draws the ground of some saves (seed 1 year 60, seed 22 year 400) as flat streaked blue-grey. It did so before the weather work too.
- The headless smoke test compiles no shaders. After changing a shader or a shared `.gdshaderinc` (the storm include is used by `clouds.gdshader` and `air_field.gdshader`), run a windowed capture and search its error output for `SHADER ERROR`: a uniform one user lacks breaks only that one, and the picture still comes out.

## Blender

- `societas_art.build_family()` opens an empty file and so discards whatever is open. In a live Blender session, check for unsaved work and ask first.
- Exporting over a live connection fails without an active object. Call `build_family(..., export=False)`, then the glTF exporter inside `bpy.context.temp_override(...)`.
- Do not switch or remove the window's scene from a script: it crashed Blender.
- Bake textures at most six layers to a call, or the call times out.
