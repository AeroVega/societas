# First-player residual risk · December 29, 2026

For Connie only. Keep the [observation sheet](first-player-observation.md) separate.

Use the **cache-prepared blind copy on this PC**: open `C:\Users\conno\.t3\worktrees\societas\b76bbe8e-356176045e5964b6\build\blind\Societas.exe` with the whole `build\blind\` folder intact (do not move `Societas.exe` without `override.cfg`, `Societas.pck`, and `societas_sim.windows.template_debug.x86_64.dll`). Its separate profile (`%APPDATA%\SocietasB76blind`) contains only local graphics caches (`shader_cache`, `vulkan`) and no preferences, saves or story fixtures. Keep the previous readiness build as fallback. Another Windows account, a driver change or a fresh profile may bring the long cold-shader wait back.

PR #143 merged as `158b1c83`. This worktree started on integrated main at `1985363df5fad7f1cef5be6001e0ea851f485ad0`, including #137. Exported `10006ea3d98f515ec44072c2ec4348908735e06f` with `tools/export-playtest.ps1 -NoBuild -NewGameOnly` after rebuilding all three targets. The old worktree had the reports but no build directory at inspection. The control is a fresh baseline export. Nothing was written to either the owner or readiness player profile.

## P0 · Launch — mitigated on this PC

Windows 11, RX 9070 XT, Vulkan Forward+, Godot 4.8, High, maximized on 2560 × 1440. Mailbox fell back to Enabled. Launched separate copies with unique custom user directories, verbose logging, a 230 ms Windows message timeout and roughly two-second screenshots. Another window covered part of the title, so these are bounds for the visible message and lit menu background. No shared or driver cache was cleared.

| Profile | Explanation visible by | Long gap in message replies | Lit background by |
| --- | --- | --- | --- |
| Integrated control, fresh | 13 s | about 16–85 s | 89 s |
| Candidate, fresh | 6 s | about 22–78 s, also a pause around 15–22 s | 82 s |
| Candidate, only local graphics caches copied | 5 s | no comparable gap | 19 s |

There are several waits. Initial device, scene and audio setup precede the first usable frame (roughly 3–6 s of missed probes). After the emblem, Backstage reads the main scene and textures, assigns materials one per frame, draws hidden variants and builds scenery. Both fresh logs had 157 shader misses. The four large High terrain variants queued immediately after the textures wrote 0.94–1.10 MB caches around 22, 36, 50 and 63 s on the candidate. Vulkan pipeline cache updates continued during the gap. Models loaded after replies returned. File timestamps show completion, not individual compiler CPU time. With just the control's shader_cache and vulkan directories copied after exit, zero misses and only short later timeouts. Opening headless checks overlapped the warm run. The Windows hung flag sometimes stayed set even when messages succeeded.

The first emblem frame now explains the pause. Text follows actual loading phases, without estimating a percentage. Skip still opens the menu. Queuing one item a frame cannot bound the renderer's wait for a first draw. Moving scene tree or viewport work onto a worker is unsafe, and simply delaying these draws risks interrupting First Light. The clean-profile stall remains. Rehearse on a disposable copy before any change of hardware or driver.

## P1 · Fast weather — mitigated, motion compromise accepted

Regenerated the v67 first-naming saves with the legendary biomes report's native diagnostic. Current seeds 22 and 24 gave years 600 and 1000. Used High settlement views over each biome's heart at 1, 240, 300 and 360 km. Both distant regions were distinct, the close forest densely wooded and the basin pale with a visible salt crust. Original camera files were unavailable. The flash check used the resulting 300 km View Lines, 1280 × 720, ordinary flashes, four seconds at each uncapped setting.

| Peak flashes/s | Season | 1 year | 3 years | 10 years | 30 years |
| --- | --- | --- | --- | --- | --- |
| Seed 22 | 0 | 0 | 0 | 0 | 0 |
| Seed 24 | 0.5 | 0.5 | 0.5 | 0 | 0.5 |

55–60 fps. At the fastest setting only 54 and 50 years elapsed. The [earlier 10/s peak](first-player-readiness.md) came from the old clock. These samples neither recreate an identical storm nor certify photosensitivity safety. Keep the 0.02 rate. At more than about 1.58 world days/s, including Chronicles' week/s cap, natural fronts are illustrative. They advance only 0.28 storm days per 14 s before a new sample, with 2.5 s crossfades. The 40 s clock test covers two resamples and the return to live weather. Raising the rate alone already failed at 0.1 in the prior sprint. Smoothing the whole image risks dragging terrain or player clouds across the camera. No storm, clock or rendering edits.

A separate crossing tour (`build/crossing/`) swept speed 3 → 4 → 5 → 8 → 4 across 300 km (360 → 240 → 360 km; 1,935 frames, median `frame_ms` 16.69, p95 25.42, max 51.46; median `gpu_ms` 11.67, max 23.42) with coherent clouds and no visible discontinuity across the 300 km boundary. Casting player rain at 300 km immediately raised a visible cloud bank (`before.png` → `after.png`, `cloud 0.32`, `rain 1.2 mm/h`) and stayed live down to 2.6 km (`near.png` → `called.png`, rain streaks, shifting wind `0.0` → `-3.4, 2.9`, `rain 1.7 mm/h`, `cloud 0.45`).

## P1 · Rain regression check — resolved

The mixer starts layers at random points. The old check compared total energy from one 0.8 s draw per strength, even though it printed RMS. Buffers ranged from 32,768 to 36,864 frames. Medium and heavy loops vary enough that the earlier isolated readings reversed. There was no clipping evidence. Comparing total energy adds a frame-count bias. The revised check seeks to six evenly spaced phases of each loop, discards 120 ms after seeking, enforces both original peak bounds in **every** window and compares combined RMS. The two passes gave light/steady/heavy 0.02849/0.07639/0.16900 and 0.02845/0.07646/0.16892. The first overlapped other checks. Isolated verbose audio passed in 83.5 s. The 25 s reference predates a workload of nine creatures × four recordings × 1.25 s, already 45 s before music, silence and rain. Audio volume persistence (`music` and `ambience` via `user://settings.cfg`) round-tripped cleanly, and `audio_test` verified score transitions, muting, and stone-strike timing. Remaining uncertainty: automated bus capture and standalone audio load logs cannot substitute for human listening through speakers. No threshold or mix change.

## P1 · Agency — mitigated, design choice open

The Way Stays Open already requires an open route carrying goods when offered. Cargo and both endpoints eating at least 90% must coincide in 15 of 20 seasons including the last. The board checks outcomes, never who supplied the salt. A prior pan could help, but the earlier award is no evidence it did. A matched test now pays the quoted Mana and Acumen without a cast, with no jump, and withholds both after a missed final delivery despite spending. The first fixture assumed a particular offer appeared immediately and failed. It now follows board rotation. Offers explain independent success and new Record entries repeat the terms and label the challenge reward. Existing entries remain as written.

Weather watches compare food with and without the cast, require local gain and positive net benefit including downwind losses. Bread for all can finish without a rescue. A qualifying rescue must start after the pledge, even when it settles in season 20. Goods, growth and trade watches compare later readings with the starting place. They can capture delayed benefits or independent progress. A met Chronicles watch can unlock a generation and normally Acumen. A challenge alone cannot. Connie's decision is whether these before-and-after goals should ever require stronger evidence of causation. No new activity requirement or balance change.

Matched default seed 1, Chronicles, year 4, 30.33 Mana. Thothotur's Bread at the Hearth paid 4 Mana for 12/12 fed seasons in all five branches. Passive finished at 34.63 Mana. Rain immediately before or after acceptance gave +0.2% food against 2% needed. Rain over Ollauto also gave +0.2% there. All three ended at 24.43 Mana. Clearing Thothotur's sky lost 17.6% food and ended at 26.43 Mana. No branch earned Acumen or a jump. The failed intervention still got the settlement outcome reward. The first probe stayed at year zero under the Chronicles speed cap. The comparison used the existing uncapped test aid and verified year 7. An initial antipodal cast was rejected and replaced by the accepted Ollauto cast.

## P2 · Standard playtest export — resolved (Stories of the Aru removed)

The generator from #54 (`tools/first_rains.gd`) expected the original seed 1, grid 6, climate 4 family to split by season 42, produce two divergent eight-season forecasts, a travelling gift and Lilada after 800 seasons. Replaying it gave three groups at the opening, one flame branch at season 42 and no Lilada at 800, failing standard export at “The handoff is missing.” With and without the diagnostic override, the replay reached years 10.5 and 200.

Because the Stories of the Aru mode was out of date, Connie decided to remove it rather than re-author four scripted saves. Removed `aru_stories.gd`, `tools/first_rains.gd`, `story_test.gd`, `generation_test.gd`, and their title/game/main/automation hooks, and removed the generator call from `tools/export-playtest.ps1` (keeping `-NewGameOnly` as the isolated-profile export path). Standard `tools/export-playtest.ps1` now completes cleanly and produces `build/playtest/Societas.exe`.

## P2 · Integration and performance — accepted

Loaded the Phase 5 v66 worlds directly without writing them back. Year 1000 seeds 7 and 9 showed 17 of 59 and 4 of 17 contacts by sea and 162 and 250 communities using sewn-plank ships. Three contacts on 7 recorded reunions. Searching recent Record titles alone found none. The contact data and the ten food/sea tests cover more than that search. Seeds 22 and 24 showed 43 and 42 living beasts in the simulation snapshot. No forced placement or probability change. Save version 67, reader floor 64 unchanged.

Matched High standalone tours, same PC, 1920 × 1080 requested, same paused v67 files, directions and tilt. Median viewport GPU ms including the storm field where active, two seconds per view, in run order. A is integrated main, B the candidate. All four exited 0. Some headless diagnostics overlapped A1, B1 and B2. The first view returned only 74 and 71 frames in the first two runs, then 120 each. First visits can still hitch. No consistent large GPU regression in this sample.

| Seed, distance | A1 | B1 | B2 | A2 |
| --- | ---: | ---: | ---: | ---: |
| 22, 300 km | 10.11 | 10.57 | 10.86 | 10.94 |
| 22, 1 km | 11.64 | 11.71 | 11.66 | 11.64 |
| 24, 300 km | 12.29 | 11.27 | 10.72 | 10.83 |
| 24, 1 km | 10.00 | 9.98 | 10.86 | 10.86 |

A final 10-minute interactive standalone session ran on a separate disposable copy (`build/session/Societas.exe`, identical SHA-256 EXE/PCK/DLL to `build/blind`, separate profile `SocietasB76session`), stepping through title, First Light, worldbuilding, Age of Life (`before_the_age_of_life.societas`), naming (`the_first_tool_users.societas`), Chronicles, autosave rotation and quicksave (`quicksave.societas`, 2.75 years into Part 2, 3 groups, 20.04 Mana), then exited 0. All five v67 saves read back with intact metadata and `quicksave.societas` reloaded cleanly into `SimCore` with no error message.

## P2 · Shutdown leaks and verification cost — accepted

**Shutdown leaks.** Normal standalone runs (`build/control`, `build/candidate`, `build/verify`, and the 10-minute `build/session` run in `build/play-101057.log`) all exited 0 with zero logged errors, ObjectDB/RID leak lines or resource-in-use warnings. Repeated world creation, save, reload, skip, reduced motion and returns to title in `opening_test` also exited with zero ObjectDB or RID leaks and zero orphan nodes (`skip`/`reduced`/`off` all `[3989.0, 0.0]`). The remaining leak lines are headless test-exit noise rather than live accumulation:

- `smoke_test` logged 15 ObjectDB instances: 14 `RefCounted` (`Reference count: 0`, inherited Godot headless exit noise) plus 1 `Node` (`Soundscape._rain`, created as a member in `soundscape.gd` and only attached in `_ready()`, which the standalone unit check `snd_script.new(); ...; snd.free()` never enters; live `Soundscape` always enters the tree).
- `audio_test` logged 10 `RefCounted` (`Reference count: 0`), same inherited headless exit noise.
- `flow_test` passed in 328.6 s (exit 0) and logged 14 detached Controls (`11 HBoxContainer`, `3 Button`) + 14 `Object`, keeping `1 FontFile`, `1 DPITexture`, `6 StyleBoxFlat`, `5 ImageTexture`, `10 Image`, `20 TextLine`, `3 TextParagraph`, `5 DummyTexture` / `26 ShapedTextDataAdvanced` / `1 FontAdvanced` RIDs, and `1 resources still in use at exit` (the referenced `FontFile`) alive when `automation.gd` calls `get_tree().quit(code)` directly from Part 2 without returning to title.

**Verification cost.** Setup found the worktree build record. Rebuilt extension, native and bounds-checked executables after the last code commit (`10006ea3`). Verified the clean runtime stamp (`10006ea`, `dirty: false`) and identical SHA-256 for the EXE, DLL and pack across `build/blind/` and `build/session/`. Hygiene, launcher, 718 native (199 s), 301 checked (102 s with six workers, 85 s alone with twelve), script check (4 s), smoke (7 s), opening (51 s), audio (83.5 s isolated) and flow (328.6 s) all passed. Both checked runs warned `SLOW` against the 55 s reference. Default-world save continuation took 102 s in the parallel native run and 47/74 s in the checked runs; on the isolated checked run that single test plus the final 7 s timed section account for almost the entire stage. Save equality passed. No performance limits or test assertions were weakened.

Local disposable evidence (`build/crossing/`, `build/biomes.jpg`, `build/flash22/`, `build/flash24/`, `build/play-101057.log`, `build/session/`) stays untracked and out of the PR.
