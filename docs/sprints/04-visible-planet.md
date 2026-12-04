# Sprint 4: a planet you can see working

You are building sprint 4 of **Societas**, a real-time god game on a planetary scale. This file is your brief, and it is self-contained: read it, then read the files listed under "Read first", and start. The project owner, Connie, has settled every design question this sprint needs. Don't stop to ask. Make sound decisions, write them down, and keep going. This is a long autonomous run: work through it in phases, verify as you go, and leave the repository building, passing its tests and launching.

**Branch:** `t3/sprint-4-visible-planet`. **Plan:** `docs/sprints/04-visible-planet-plan.md`. **Report:** `docs/sprints/04-visible-planet/REPORT.md`.

Sprint 3 made the planet feel alive and gave the player a bigger hand ([prompt](03-living-planet.md), [report](03-living-planet/REPORT.md)). Sprint 4 makes the simulation visible on the planet itself, not only in the data layers. It works on milestones 1 and 8 of the roadmap.

## Why this sprint: Connie's sprint 3 playtest

Connie played the sprint 3 build on Dec 4, 2026. In their words:

> "My biggest critique is that the game still feels static and not alive. The biggest defender of this is that when I started a volcanic age, I did not see any evidence on the planet surface itself that one was happening. Where was the smoke and ash? Where was the general lighting mood changing? I did not see any clear evidence of that. [...] From my perspective, it's still not entirely obvious what is happening under the hood beyond the dry data visualization layers."

They are right about the cause. A volcanic age already changes the air, the temperature and the sea, but the game shows that only in the dials and the overlays. The one visible sign, the steam and pale sky in `globe.set_steam`, starts only when the planet is already near a runaway (the fate's `hot` value past 0.35), so a single volcanic age shows nothing. The sim also doesn't keep where a volcanic age is erupting after it starts: it raises the lava province and then only adds global outgassing.

Connie's small notes from the same playtest, word for word:

> - we need a data visualization layer of the ocean currents.
> - I should be able to toggle hide the moon from view. When it's between the camera and the planets it blocks my line of sight.
> - I should be able to toggle hide the sun from view. It's bright light popping in and out in the background can be distracting after some time.
> - I should be able to toggle hide the clouds from view. It blocks the terrain.
> - clouds seem to be banding only around the equator. It doesn't look realistic.
> - A brush mode: Different brush types. Scroll to zoom, shift scroll to change brush size, ctrl scroll to change brush strength. Left click raise terrain, right click lower terrain. Middle click to move the camera around. Smooth and roughen terrain options.

**The test for this sprint:** start one volcanic age on a default planet, with every data overlay and the mini-map column hidden. A player who has never read a dial should see that something is happening, where it is, and that the whole planet's air has changed.

## Scope

In priority order. The first two items are the sprint; the third and fourth are smaller and must also land.

### 1. Events you can see (top priority)

- **Volcanic ages:** ash plumes and smoke rising from the lava province and drifting on the real winds, and a dimmer, hazier sky while the age lasts. Overlapping ages look worse than one.
- **Comets:** a visible streak as the comet comes in, the strike, and the crater it leaves (sprint 3 already cuts a 140 km crater into the terrain).
- **Steam over hot seas:** steam that grows as the sea warms, following the simulation's sea temperature, not only at the edge of a runaway.
- **Everything comes from the simulation.** Each new visual is driven by a quantity the simulation computes. Where the simulation lacks one, add it to `sim/core` with tests: for example, where each running volcanic age is, and how much ash or haze the air holds and where the winds carry it. Nothing is decoration (design notes, "Art direction decisions").
- **Facts first, then distort.** Start from the real behaviour of volcanic ash, sulfate haze and outgassing (how far plumes travel, how long haze lingers, what it does to sunlight), then bend it as play needs and log each distortion with the real value. Whether ash or haze also changes the climate is yours to decide from the facts; if it does, its effect on balance goes in the review list. Never let a visual contradict the simulation.
- **Visible at every speed.** At 1 million years per second a 3-million-year volcanic age lasts 3 seconds of real time. Sprint 3 solved the same problem for the day with an illustrative pace that the time bar announces. How events stay readable at geological speed (an illustrative pace, a lingering trace, or something else) is yours to decide and log, and goes in the review list.

### 2. A sky that sets the mood

- The sky and the light on the surface follow the simulation: hazier and redder as the air thickens, dimmer under ash, white when the planet freezes.
- This covers the atmosphere's rim around the globe, the colour and strength of sunlight on the surface, and the sun's own look through haze.
- What drives each change (carbon dioxide, water vapour, ash, ice cover, temperature) and by how much is yours to decide from the facts, and to log.

### 3. Connie's small notes

- **An ocean currents data layer:** an overlay and a mini map, beside the existing seven (True colour, Temperature, Rainfall, Biomes, Winds, Ice cover, Cradles). Sprint 3's current streaks in True colour stay. How the layer shows warm and cold water and direction is yours to decide.
- **Toggles to hide the moon, the sun and the clouds,** each on its own. Where the toggles live and their hotkeys are yours to decide; check them against the existing keys in `game/scripts/main.gd` and the help list in `game/scripts/ui/hud.gd`.
- **Clouds that aren't only an equatorial band.** Today clouds come from rain, rising air and humidity, which piles them along the equator. Find out where real clouds sit (for example the storm tracks of the middle latitudes and the low cloud decks over cold seas, as well as the equator, and the clear skies over subtropical deserts), and drive the clouds from the simulation fields that explain that. Clouds stay a picture of the climate this sprint: making them feed back on the climate is milestone 2, not this sprint.

### 4. Connie's brush mode

Build it as Connie wrote it (above):

- **Brush types,** including **smooth** and **roughen**.
- **Scroll** zooms, **shift-scroll** changes the brush size, **ctrl-scroll** changes the brush strength.
- **Left click** raises terrain, **right click** lowers terrain.
- **Middle click** moves the camera.

Today's controls, for reference: R, L, M and D pick the Raise, Lower, Smooth and Drag brushes; left-drag sculpts; right-drag spins the globe while a brush is on; `[` and `]` change the size; size and strength are sliders. Connie's mapping replaces right-drag spinning in brush mode. These are yours to decide and log, staying as close to Connie's words as possible:

- What left and right click do for brushes that don't raise or lower (smooth, roughen, drag).
- Whether Raise and Lower remain separate brush types once both mouse buttons sculpt.
- How the camera moves when no brush is on (today's left-drag and right-drag spin can stay).
- Whether `[` and `]` and the sliders stay alongside the scroll controls.

Update the help list and the brush panel's note to match.

## Open review items from sprint 3

Connie hasn't answered the sprint 3 review list yet ([sprint 3 report](03-living-planet/REPORT.md), "Decisions and distortions for your review"). Don't change these numbers this sprint, and carry the unanswered ones into this sprint's review list so they stay in front of Connie:

- The illustrative day and year (one turn every 20 s, a 60 s year).
- The runaway thresholds and stages (four overlapping volcanic ages are fatal).
- The acts' sizes (a comet's 25 m of water, a volcanic age's outgassing).
- The best-bay weight (0.3).
- Whether new planets should start with a moon.

## Out of scope

These are decided or planned, but not this sprint. They wait in [05-next-sprint-DRAFT.md](05-next-sprint-DRAFT.md) and [ROADMAP.md](../../ROADMAP.md):

- The first chapter: the era-read scoreboard, fast-forward to first life, settings that lock in at first life, hard presets that drift toward danger, and the moon lengthening the day.
- Tectonics, and clouds that feed back on the climate.
- A cinematic mode (parked on the roadmap).

## Decisions this sprint builds on

- **Facts first, then distort.** Model the real mechanism and know the real numbers first. Then bend them as far as play needs, and log every distortion with the real value and the reason. See "Science: facts first, then distort" in the design notes.
- **Everything happens through geography.** Every power works through the physical world: you shape the stage, never the actors.
- **Everything on screen comes from the simulation.** Green means life, True colour is the default view, and hexes are never visible outside developer mode.
- **A planet that feels alive** (design notes): the sun, the day-night line, clouds on the winds, currents and seasons from sprint 3 stay.
- **Losing and acts** (design notes, "Losing: runaway Venus and Mars" and "Shaping the young planet"): warning signs build before a runaway, and water changes through events, not sliders.

## Read first, in this order

1. `AGENTS.md`: the always-on working rules for this repository. Follow them.
2. `docs/sprints/03-living-planet/REPORT.md`: what sprint 3 built, how to run it, its measured costs and its known issues.
3. `docs/technical-design.md`: the binding specification. Entries marked **Decided** are fixed. Entries marked **Proposed** are the working plan. The decision log at the end records everything decided while building.
4. `docs/design-notes.md`, especially "A planet that feels alive", "The simulation you can see", "Art direction decisions", "Science: facts first, then distort" and "Shaping the young planet".
5. `docs/architecture.md`, `ROADMAP.md` and `README.md`.

## Hard constraints

These carry over from sprint 3's brief.

- **Branch and pull request:**
  - Work only on a branch, never on `main`. If you were started on `main`, create `t3/sprint-4-visible-planet` first.
  - Commit small and often with clear messages, and push at the end of each phase.
  - Don't rewrite history.
  - When the work is done, use the `full-stop` skill to take it to a pull request into `main` that is ready to merge: description written, checks passing, review feedback addressed. **Don't merge it.** Connie merges. Put the pull request link at the top of the report.
- **Architecture:**
  - `sim/core` is pure C++17 with no Godot includes.
  - `sim/bindings` is thin: it converts types and forwards calls.
  - Per-cell data lives in flat arrays indexed by dense cell id.
  - Godot reads immutable snapshots and sends commands.
  - No simulation logic in GDScript. See sections 2 to 4 of the technical design. Visual effects may animate in shaders and GDScript, but what they show (where the ash is, how thick the haze is) comes from the snapshot.
- **Determinism:** the same seed and the same recorded commands give identical state. Only the simulation's own seeded randomness is allowed, never global randomness.
- **Build and run** (PowerShell, from the repository root):
  - `tools/build.ps1 -Tests` builds the extension and runs the native tests.
  - `tools/smoke-test.ps1` runs the headless Godot check.
  - `tools/run-demo.ps1` builds if needed and opens the game.
  - `tools/benchmark.ps1` runs the frame-rate benchmark.
  - `tools/screenshots.ps1` regenerates the screenshots.
  - `tools/common.ps1` finds Godot and SCons. Never hard-code the Godot path, and never write into the Godot install folder.
- **Platform:** Windows, MinGW-w64 g++, SCons through Python. Don't install system software. Python packages through pip are fine for tool scripts.
- **Never lose the user's work:** don't delete files you didn't create, and don't run destructive git commands.
- **Dependencies and assets:** prefer no new dependencies. Binary assets go through Git LFS. Prefer generating things in code (procedural smoke, ash and haze in shaders) over adding binary files.
- **The 60 fps floor holds at every time speed,** including 1 million years per second, with plumes, haze and clouds on screen. A 30 Hz sim tick stays inside its 33 ms budget on the reference machine.
- **Backwards compatibility is not a priority.** Breaking changes are fine: save formats, settings files and interfaces may change, and old saves don't need to load. Don't write migrations or version fallbacks for old builds. Bump the save version when the format changes, and refuse an old save with a clear message rather than crash or load it wrong. See "Development principles" in [docs/README.md](../README.md).

## Working method

- **Phases:** write a plan in `docs/sprints/04-visible-planet-plan.md` with a phase table, riskiest first. Finish and verify each phase before starting the next. Each phase ends with tests passing, the build green, a commit, a push and an updated phase table.
- **Tests:** write them with the code, not after. For each change, state the observable behaviour and the regression risk, and test both. New simulation fields get native tests (for example, ash follows the winds and fades once the age ends; steam rises with sea temperature). New controls get checks in the play-scene flow test.
- **Look at it:** visual work is judged by looking. Take screenshots and frame captures in True colour with the overlays and the mini-map column hidden, before and after each visual change, and run the test above (one volcanic age, nothing but the planet on screen). Get an independent visual review of the captures and fix what it finds.
- **Decision log:** whenever you decide something the documents leave open, add a dated line to the decision log in `docs/technical-design.md` with the reason. Update the relevant section too.
- **If stuck:** after a few honest attempts, record the problem in the report, put in the simplest workable stand-in, and move on. A thin working feature beats a stuck perfect one.
- **Measure, don't guess:** report performance as numbers, with the machine they came from. Don't claim a result you didn't run.
- **Skills:** use the planning, verification, debugging and review skills available to you. Finish with an adversarial review of your own diff and fix what it finds.
- **Questions for Connie:** anything that truly needs Connie goes in the report's review list. Pick a reasonable default and continue.
- **Docs:** update `README.md`, `docs/architecture.md`, `docs/technical-design.md` and `ROADMAP.md`. Remove from the roadmap what this sprint completed. Keep sprint plans out of `docs/design-notes.md`: design decisions go there, work plans go in this folder.

## Definition of done

- `scons`, `scons tests` and the smoke test pass from a clean checkout.
- The test for this sprint passes by eye: one volcanic age on a default planet is plain to see with every overlay hidden. The report shows it in screenshots, before and during.
- The outcome can be walked through by hand, and the report says which steps were checked by a person and which only by script.
- The benchmark holds 60 fps at the 1% low at 2560 × 1440 at every speed, with a segment that has a volcanic age running, or the report says by how much it misses and why.
- Every author decision above is honoured. Every new technical decision is in the decision log.
- The report is `docs/sprints/04-visible-planet/REPORT.md`, written in the same honest style as the earlier reports, with a review list for Connie (including the open sprint 3 items) and a "For Connie to try" list.
- A pull request into `main` is ready to merge and is not merged.
