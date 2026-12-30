# A Civilization You Can Understand

Sprint 4 of [the December 29 blind playtest plan](december-29-blind-playtest-plan.md). Branch `laconia/dec29-civilization-understand` from verified `main` `4203d09bff46c8fcdcfc76ef0cd024cbe5a90e51` (PRs #146 and #147 merged).

No simulation rules, prices, rewards, balance numbers, save formats, or art assets were changed. All 18 Mana powers and all 52 Acumen choices remain reachable at their original costs and conditions. The guided onboarding in `game/scripts/ui/shell/first_steps.gd` is kept intact.

## Before and after

Early Chronicles (Year 1, 10 Mana, 0 Acumen): World Overview now opens with one legible `Next decision` (community, need, purpose, real forecast, and direct preview action) instead of an empty "no community is in trouble" placeholder, and Powers opens on `Ready now` instead of all 18 powers in one scroll wall.

![Early World Overview and Powers before and after](a-civilization-you-can-understand/early-world-and-powers.png)

Acumen ("Help their people") in early (Year 1, 0 Acumen) and mature (Year 118, 4 Acumen) worlds: opening on a foraging band no longer defaults to `Keeper of grain` ("Needs fields") or dumps 52 orange-red rows; mature settlements curate 6 fitting choices instead of 27 while `All (52)` preserves the full searchable catalogue with explicit requirement text on every row.

![Acumen early and mature before and after](a-civilization-you-can-understand/acumen-before-after.png)

Mature World Overview (Year 118, Blagri crowding with resident voice and rain forecast, no duplicate `Needs attention` card), active intervention loop (`Following your decision` with receipt, purpose, residents' response, and Record link), 0 Mana empty state (`No powers are affordable right now`), and 130% text scale accessibility check.

![Mature decision loop, active watch, 0 Mana state, and 130% text scale](a-civilization-you-can-understand/decision-loop-and-a11y.png)

## What changed

- **`game/scripts/ui/chronicle_catalogue.gd`** (`ChronicleCatalogue`): separate progression and requirement classifier for all 18 Mana powers and all 52 Acumen choices from live simulation state. Classifies affordability and real world applicability (for example, farming fields for Blight, settled villages for Plague, stirring volcanoes/faults for Ease the ground, farming/river/village fit for Acumen Great People and native `get_acumen_project` requirement text).
- **`game/scripts/ui/chronicle_decision.gd`** (`ChronicleDecision`): separate legible decision-loop component surfacing one community, its real need and purpose, an honest simulation forecast (`SimCore.food_advice`, local land suggestions, or ready Acumen), residents' response (recent resident voices and remembered myths), and direct causal links to The Record (`show_record_chain`).
- **`game/scripts/ui/part2_hud.gd`**: adds `Ready now` vs `All powers (18)` progressive disclosure to the Powers panel (defaulting to `Ready now` in Chronicles and `All powers` in Sandbox), surfaces `Coming into reach` powers with explicit requirements, adds an informative 0-Mana empty state, and appends requirement text to every full-catalogue row so hover is not required.
- **`game/scripts/ui/acumen.gd`**: defaults to `Suggested here` in Chronicles (with `All (52)` searchable/filterable by category one click away, and default in Sandbox), picks a community-fitting default choice on open (`Lean years` / `Council speaker` for early bands instead of `Keeper of grain`), explains how to earn Acumen at 0 balance with a direct link to Challenges, and displays truthful requirement lines on every choice.
- **`game/scripts/ui/shell/world_page.gd`**, **`place_page.gd`**, **`generations_page.gd`**: integrates `ChronicleDecision` into World Overview (hiding automatically while `first_steps.gd` guide is visible, deduplicating the featured problem/watch below), enriches Place and Generations watch cards with residents' response and `See historical outcome in The Record` links, and shows fitting Acumen readiness on the Place page.
- **`game/tests/flow_test.gd`**: adds focused regression checks for progressive Powers disclosure, all 18 powers reachable, progressive Acumen disclosure, all 52 choices reachable, and World Overview decision legibility.

## Verification

Tested on Windows (Godot 4.8.stable Vulkan Forward+, Radeon RX 9070 XT, build stamp `4203d09`).

- **Repository hygiene (`tools/ci.ps1 -NoBuild -SkipNative -SkipGodot -SkipLauncher -SkipChecked`):** PASS (core/bindings boundary, `thread_local`, tracked build artifacts, planet-space camera queries, Git LFS payloads, Markdown doc links).
- **Script check + Smoke + Opening + Flow (`tools/smoke-test.ps1 -NoBuild`):**
  - Script check: PASS (165 scripts loaded, 4 s).
  - Smoke test: PASS (10 s).
  - Opening test: PASS (62 s; machine shared CPU with background work, below 1.5× `SLOW` threshold).
  - Flow test (including new Sprint 4 assertions and PR #146 onboarding assertions): PASS (267 s; prior attempt failed 3 trail checks because the new World/Powers assertions had been placed inside `_check_receipt` and reset the trail before `_check_run_until`—moving them to the end of `_check_shell` resolved all 3).
- **Comprehensive Sprint 4 verification (`verify_sprint4.gd`, 37/37 checks PASS):**
  - Early Chronicles (`the_first_tool_users.societas`, year 1, 300 people, 3 groups, 10.0 Mana, 0 Acumen): verified `Next decision` with forecast, onboarding guide non-interference and handoff, Powers `Ready now` (6 of 18) and `All powers` (18/18), Acumen default choice (`Lean years`, not `Keeper of grain`), `Suggested here` (6 rows) vs `All (52)` (52/52 reachable).
  - Varying real balances: tested 10.0 Mana (6 ready), 4.0 Mana (1 ready), 0.0 Mana (0 ready + empty state), 20.8 Mana (7 ready), 0 Acumen, 1 earned Acumen (2 ready), 4 Acumen (6 curated out of 27 sim-ready), and Sandbox mode (defaults to full catalogue).
  - Save/reload: saved mid-watch after `Bring game` (6 Mana), reloaded from bytes, verified exact Mana balance and `Following your decision` restored cleanly.
  - Accessibility: verified 130% text scale (`text_size = 1.3`) and `reduce_motion = true`; all visible workspace buttons keyboard-focusable (`focus_mode != FOCUS_NONE`) and named; non-color requirement words accompany semantic color cues.
  - Uninterrupted 30–60 minute equivalent Chronicles flow: Year 1 `Bring game` (6 Mana) -> watch ran uninterrupted at Chronicles' live speed until settled (`state=1`, met goal, earned `+1 Acumen` and 30-year Time Jump) -> opened Record causal chain -> spent 1 Acumen on `Lean years` from `Suggested here` -> took earned 30-year Time Jump (`year 3 -> 33`) -> verified post-jump World Overview resumed with a legible `Next decision`.
- **Visual before/after captures:** 15 matched 2560×1440 GPU captures across early, mature, 0-Mana, active-watch, full-catalogue, and 130% text-scale states; inspected all rendered panels and fixed three issues found on first look (`set_powers_show_all` user flag, Plague applicability on year-1 bands, affordable land forecast priority over unaffordable rain, and duplicate `Needs attention` problem card on mature worlds).

## Limitations and unresolved first-session confusion to watch

- **No human blind playtest yet:** all verification above is automated and visual review. Another uncoached blind playtest is needed to confirm whether a new player can explain one community decision from need through historical outcome without coaching.
- **Unresolved first-session nuances worth watching in playtest:**
  1. **Land interventions vs top-bar Powers:** early local improvements (`Bring game`, `Plant forest`, `Enrich soil`) live on a community's Place page (`What you can do here`) and are surfaced via `Next decision`, while top-bar `Powers` holds regional/map-targeted powers (`Rain`, `Clear skies`, `Sea mist`, `Early thaw`, `Shape the land`). A new player clicking top-bar `Powers` first might still wonder where `Bring game` lives.
  2. **Early Mana scarcity after one action:** spending 6–10 Mana in year 1 leaves the player waiting several harvests (at Chronicles' 1 week/s cap) before another intervention is affordable; the new 0-Mana state and `Next season ›` / `Run until it shows` cues clarify this, but pacing feel still requires human feedback.
  3. **Resident voices timing:** residents do not always emit a new voice on the exact season an intervention lands (`chronicles.cpp` schedules voices organically), so active watches honestly say `"none recorded yet"` until the community speaks.
  4. **Headless shutdown warnings:** headless Godot exit logged 58 ObjectDB instances and 14 CanvasItem RIDs on `flow` (matching inherited main `a-first-foothold.md`). Native C++ tests were not rerun because no C++ files were modified.
  5. **Small viewports / assistive screen readers:** verified at 2560×1440 at 100% and 130% text scale, plus keyboard focus flags and accessibility names; 1280×720 at 130% scale and live NVDA/Narrator testing remain unverified.

## Integration notes

- `ChronicleCatalogue` and `ChronicleDecision` live as standalone scripts (`game/scripts/ui/chronicle_catalogue.gd`, `game/scripts/ui/chronicle_decision.gd`) and touch zero camera, brush, worldbuilding, cinematic, or `first_steps.gd` code, minimizing merge conflicts with parallel Sprint 2/3/5 branches.
- In `game/scripts/ui/part2_hud.gd`, `_tools` (18 buttons), `GROUPS` (6 groups), and `TOOL_GROUPS` (18) remain intact for existing hotkeys and tests.
- In `game/scripts/ui/acumen.gd`, `_list_balance` preserves `"You have %d Acumen."`, `_money` preserves `"Costs %d Acumen. You have %d."`, and `Choice0`–`Choice51` remain addressable in the full catalogue.
