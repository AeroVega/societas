# A World to Begin With

[Before, 6 seconds](a-world-to-begin-with/before.mp4) · [After, 22 seconds](a-world-to-begin-with/after.mp4) · [Spoiler-free observation sheet](a-world-to-begin-with/observation-sheet.md) · [December 29 plan](december-29-blind-playtest-plan.md)

Branch `curated-tutorial-onboarding` from verified `origin/main` `c6710ac52a21123e24273eb26f941f32e4205d2f` (after PRs #146–#150 and the Godot 4.8 project metadata update).

No simulation rules, prices, rewards, save formats, or art assets were changed. All custom worldbuilding controls, normal cinematics, Mana powers, and Acumen choices remain intact and unrestricted outside the tutorial.

## Before and after

New Game previously opened directly onto a scrollable six-axis astronomical wall with no recommended start and no tutorial toggle. It now opens on **Recommended world — A World to Begin With** with a clearly labeled **Guided tutorial** toggle ON by default for fresh profiles, while keeping the full **Custom planet** worldbuilder and formation film one tab away.

![New Game before and after](a-world-to-begin-with/new-game-before-after.png)

Choosing **Begin in this world** jumps straight into living Chronicles gameplay on reproducible Earth-like **Seed 7** (~5–10 s), framed squarely over the homeland with three living communities across temperate rainforest, river valley, and coast, 11.1+ opening Mana, and both `Before the age of life` and `The first tool users` checkpoints saved automatically so the world continues as an ordinary campaign.

The upgraded one-step-at-a-time guide walks newcomers through camera cues and a gold map beacon, meeting a community and its climate/habitat context, contextual **Mana** disclosure while comparing free weather or local land forecasts, following the real simulated consequence and resident voice, contextual **Acumen** disclosure, and an independent decision before fading cleanly to `ChronicleDecision` on World Overview.

![Guided Chronicles loop and handoff](a-world-to-begin-with/guided-loop.png)

## What changed

- **`game/scripts/curated_world.gd`** (`CuratedWorld`): single source of truth for the recommended ready-made world (Seed 7, Earth-like presets, stock `SimCore` rules — never a scripted scenario; naturally evolves independent peoples and full campaign saves).
- **`game/scripts/ui/new_game.gd`**: adds **Recommended world** and **Custom planet** tabs over the existing obsidian/gold sheet (`OpeningLook` + `GildedOrnament`), an editable suggested first-people name, and a shared, clearly labeled **Guided tutorial** toggle (ON by default for fresh profiles; OFF by default for returning profiles with saves or completed tutorials, one click to re-enable). Preserves all custom worldbuilding axes, templates, seeds, blank slate, and formation film paths.
- **`game/scripts/game.gd` & `game/scripts/main.gd`**: persists onboarding checkpoints and `tutorial_enabled` / `guide_camera_done` in `user://settings.cfg` (separate from `.societas` saves), adds `Game.start_curated()`, `Game.apply_tutorial_choice()`, and `_finish_curated_world()` to fast-boot the curated world through stock simulation stages directly into Chronicles Year 1 framed over the homeland while saving both standard checkpoints.
- **`game/scripts/ui/shell/first_steps.gd`**: upgrades the PR #146 guide into a deliberate one-step-at-a-time flow with a gilded progress bar, practical click/hold/drag control cue pills (bound live to `Controls`), contextual **Mana** and **Acumen** disclosure, independent practice steps in both Worldbuilding (try a second terrain/water edit) and Chronicles (make one independent decision before fading), detour resilience (recognizing both Rain and local land plans like `Bring game`), single-step **Skip step**, **Pause guide**, **Skip**, **Help (F1)**, and a burnished-gold map beacon (`target_mark()`).
- **`game/scripts/onboarding_metrics.gd`** (`OnboardingMetrics`): lightweight, non-intrusive objective session instrumentation (time to playable, time to first action, time to first decision, post-fade independent decision, stalls > 20 s, refused attempts, pauses, skips, replays, help opens). Never enters the simulation or `.societas` saves and explicitly separates automated instrumentation from human playtest scores.
- **`game/scripts/ui/hud.gd`, `game/scripts/ui/shell/game_shell.gd`, `game/scripts/world_hand.gd`, `game/tests/opening_test.gd`**: minimal integration hooks for curated boot status, refusal tracking, post-fade decision tracking, map beacon rendering, and opening regression tests.

## Verification

Tested on Windows (Godot 4.8.stable Vulkan Forward+, Radeon RX 9070 XT, build stamp `c6710ac · 2026-12-29`).

- **Repository hygiene (`tools/ci.ps1 -NoBuild -SkipNative -SkipGodot -SkipLauncher -SkipChecked`):** PASS (core/bindings boundary, `thread_local`, tracked build artifacts, planet-space camera queries, Git LFS payloads, Markdown doc links).
- **Godot regression stages (`tools/smoke-test.ps1 -NoBuild`):**
  - Script check: PASS (170 scripts loaded, 4–5 s).
  - Brush test: PASS (2–3 s).
  - Smoke test: PASS (7–8 s).
  - Opening test (including new fresh-profile Tutorial ON, returning-profile Tutorial OFF, and curated Chronicles entry checks): PASS (58 s, zero orphan nodes; an initial run failed 1 check because `opening_test.gd` ran before clearing `returning_profile` loaded from the host's user saves — resetting `returning_profile` and `_tutorial_saved` in the isolated test setup resolved it).
  - Flow test (including PR #146/#148/#149/#150 guide, brush, camera, and Chronicles checks): PASS (285 s while sharing machine with baseline capture; inherited `stage-times.json` baseline is 180 s, already ~274 s on merged PR #150).
- **Comprehensive onboarding & campaign check (`verify_a_world_to_begin_with.gd`, 47/47 checks PASS):**
  - Fresh profile defaults (Recommended world + Tutorial ON, zero legendary spoilers), curated Chronicles boot on Seed 7 (3 communities, 11.1+ Mana, both checkpoints saved), Step 0 camera cue + map beacon, Step 1 contextual Mana (Acumen not dumped upfront), free Rain forecast, detour to local `Bring game` plan (6 Mana), mid-tutorial save/reload resuming Step 2 with exact Mana and zero duplicate orders, real Chronicles watch settlement (`+1 Acumen`, earned 30-year Time Jump at year 2.0), Step 3 contextual Acumen disclosure, independent decision fading the guide, earned 30-year Time Jump (`yr 2.0 -> 32.0`, population `300 -> 602`), Help (F1) Replay/Skip, returning-player Tutorial OFF default, Curated + Tutorial OFF immediate unrestricted play, Custom planet + Tutorial ON full Part 1 loop (pause, turn, zoom, Raise, Before/After climate/habitat readings, Inspect, independent `Lower` edit -> Step 4), 130% text scale (`w=473`), `reduce_motion`, live rebound key (`F10`), and single-step `Skip step`.
  - Earlier verification attempts exposed three real issues that were fixed before the passing run: (1) finishing `guide_people` on the curated path left `guide_world == 0` so `tutorial_enabled` stayed `true` for returning profiles; (2) `_poll_camera` could pan via `edge_pan` during curated boot; (3) `_finish_curated_world` called `come_down(true)` without the homeland direction, landing on the coast edge instead of Skartuk.
- **Windows standalone export (`tools/export-playtest.ps1 -NoBuild -NewGameOnly`):**
  - Exported to `build/new-game/Societas.exe` with `override.cfg` (`SocietasNewGamePlaytest`).
  - SHA-256: `Societas.exe` `29590991FB0A145D5ED45B08950828BBE7DC767929157533FF3C6B5B3AB86FED`, `Societas.pck` `20D5B66C3DE0BE198632AC375EC750A932B193650755A601300180C8BB053750`, `societas_sim.windows.template_debug.x86_64.dll` `63F8959DAE781D728F6E2ADD8FD537B29AC1E1823A2DBAF8D591263B09029917`.
  - Verified on a disposable isolated copy (`verify_standalone.gd` via `Societas.console.exe`): PASS (title build stamp, fresh profile Recommended + Tutorial ON, Seed 7 Chronicles entry, Step 0 -> Step 1 visit, save slot and `settings.cfg` persisted, exit 0, zero leaks).

## Instrumentation vs. human blind playtest

Automated instrumentation from the scripted curated walkthrough (`verify_a_world_to_begin_with.gd`) recorded:

- **Time to playable (automated):** `9.73 s` (curated world boot)
- **Time to first action / decision (automated):** `0.01 s` / `0.10 s` (scripted clicks — **not** representative of human reading time)
- **Independent decision after guide fades (automated):** `true` (spent earned Acumen on `Lean years`, then ran 30-year Time Jump)
- **Unprompted stalls > 20 s / refused attempts (automated):** `0` / `0`

**Human blind playtest metrics (not measured — never fabricated):**
- Coach interventions: `N/A (awaiting human blind playtest)`
- Misinterpreted feedback: `N/A (awaiting human blind playtest)`
- Inability to identify next action: `N/A (awaiting human blind playtest)`
- Human time to first meaningful decision & independent post-fade decision: `N/A (awaiting human blind playtest)`
- Optional self-reported overwhelm (1–10): `N/A (awaiting human blind playtest)`

Use [the spoiler-free observation sheet](a-world-to-begin-with/observation-sheet.md) for the next live human session.

## Limitations and integration boundaries

- **No human blind playtest yet:** all verification above is automated and visual review; live human observation is still required to evaluate comprehension, reading pace, and overwhelm.
- **30–60 minute continuous play:** verified via an uninterrupted curated Chronicles loop through real watch settlement, Acumen spend, and a 30-year Time Jump (`year 1 -> 32`, population `300 -> 602`); a full 30–60 minute wall-clock human session at 1 week/s remains to be played by hand.
- **Headless shutdown warnings:** headless Godot exit logged the inherited ObjectDB/RID warnings (`15` on smoke, `58` on flow, `38–40` on scripted windowed captures); standalone console verification exited cleanly with 0 leaks. Native C++ tests were not rerun because no C++ files were modified.
- **Boundary coordination:** kept strictly within onboarding state, New Game UI, and minimal shell/HUD hooks. Left `toolbox.gd` (Salt card), `land_page.gd`, `plan_page.gd`, `place_page.gd`, `weather_history.gd`, permanent causal inspector, and street-level animation mapping untouched for sibling sprints.
