# The Hard World's Film

The eon film now tells the world's difficulty. A world with no dominant hardship gets the Earth-like film (the world, first life, oxygen, life ashore, the first tool users). A hard world adds one beat for each hardship the survey found dominant, before the first tool users: the camera goes to the place the survey found it and rings it in a warm colour, with the survey's own cause. The film's length follows Time, a clock shows how far the eons have run and how much longer than the shortest world this one took, and the film ends on the Part 1 dials, each with the story behind it. Part 2's sidebar (Y) no longer carries the planet's timeline or an eons replay.

## Source and build

- Source `fc7495b` on `main` ("Let the player choose where the story begins (#42)"), branch `t3/hard-worlds-film-kickoff`. The World's Hardships and Where the Story Begins are both on `main`.
- Windows 11 build 26300, Godot 4.7.2, Vulkan Forward+, Radeon RX 9070 XT, Ryzen 7 7800X3D, 32 GB. Extension and native tests built with SCons and MinGW.
- Seed 1 throughout (seed 2 for the second Earth-like world). Native tests use grid level 5, climate level 4. Captures use the default grid at 1920×1080, High graphics, in `build/film-shots/` (local).
- Save version 18 (the film's plan is saved with the history). Version 17 and older are refused. `sim/tests/data/near_life_level4.societas` was rewritten.

## What chooses the beats

`plan_eons` plans the film from the survey at the commit (`EonHistory::film`, `sim/eon.h`).

- A hardship is **dominant** at a stage reading of 0.45 or more (the line the start's "it asks of them" uses). Volcanic risk is a share of the land inside a lava province's reach, so its line is 0.02; a world with no province reads exactly 0.
- At most **three** beats (`film::kMaxBeats`), ranked by how far past their own line. "Few good first homes" never takes a beat (it is a composite of the others).
- Each beat is the survey's reading: its place, region name, cause, and the cause index at that place picks the title ("The long cold", "A desert between peoples", "A belt of fire", …). One authored sentence says what that cause asks of the people.
- On a tidally locked world the climate beat says "One face to the star" and gives the survey's score; it never claims seasons (a first capture showed it did, and a native test now guards it).
- The closing dials: Ease and Steadiness from the stage, Time from the hardship curve, the start's difficulty, each with a sentence naming the family's worst reading and its cause. One result of a Part 1 choice at the start (the player's strokes or acts near it, the moon's steadiness, the tilt's seasons, the tidal coast) shows on the last beat when the species' circumstances name one.

Ice ages and lava over time are not modelled, so no caption gives an age to a hardship. The beat shows where the survey found it and why.

## How Time sets the span

Milestone beats (8, 9, 12, 14, 11 s) stretch by up to 30% as Time runs from 4.35 to 5.5 billion years; each hardship beat is 9 s. A film never runs past 54 × 1.3 + 3 × 9 = 97.2 s (`EonFilm.MAX_SECONDS`). Skip (Esc) always goes to the end. The clock reads "2.1 of 4.55 billion years · 0.20 longer than the shortest world". Hardship beats share the land's last stretch of history with the first tool users, so the shown age keeps running.

## After the handoff

The sidebar (Y, and the Record buttons) is now "The record": only what has happened to the people. The planet's milestones, their Show buttons and "Replay the eons" are gone from it, and `main.replay_film` is removed. The film keeps its own Replay and Meet them. Chronicles (L) is unchanged. Nothing in the simulation history or the save was changed to hide the panel.

## Contrasting worlds

Seed 1; film length from the capture driver (`--film-shots=<dir> --world=<name>`).

| World | Time (bn yr) | Film | Hardship beats (reading) | Closing Steadiness / Ease story |
| --- | ---: | ---: | --- | --- |
| Earth-like | 4.44 | 55 s | none | nothing holds the people back much |
| Earth-like, seed 2 (native) | 4.44 | n/a | none | same |
| Long winter (extreme tilt) | 4.55 | 66 s | Sunlight that swings hard (72%), Deidi 55°S 72°W | Climate holds Steadiness back most |
| Arid (dry oceans) | 4.55 | 66 s | Mountains that divide (79%), Viva 12°S 144°W | Isolation holds Ease back most |
| Tidally locked | 4.55 | 66 s | One face to the star (68%), Tailai 53°S 70°W | Climate holds Steadiness back most |
| Volcanic (six volcanic ages, native) | 4.44 | n/a | A belt of fire (reads 0.028, line 0.02) | volcanic is the matching beat only |

The arid world's isolation beat reads "mountains" because the survey's strongest cell for isolation there is high, broken ground, not desert. The film reports the survey's cause rather than the preset's name. The in-game capture of the volcanic world did not show the beat: the capture driver's six acts did not reach the survey (the native test places them beside the best homes and does). That capture is Earth-like and is not evidence for the volcanic film.

## Checks

- Native suite after the final core change: 326 test cases passed, 46 skipped, 842,590 assertions, run once alone with the smoke and flow tests via `tools/ci.ps1 -SkipChecked -SkipLauncher`. New `sim/tests/sim/film_test.cpp`: Earth-like worlds have no beats and the same shape; each beat equals the survey's reading at its cell (score, place, region, cause prefix, feature); one-hardship contrasts differ in the matching beat only (extreme tilt, dry oceans, a volcanic belt); at most three beats; Time equals the hardship curve and ends the eons; the four dials, the Part 1 choice; save and reopen keep the plan; a locked world never claims seasons.
- Godot smoke and flow tests passed (`tools/ci.ps1 -SkipChecked -SkipLauncher`). The flow test now also checks that the film has the five milestones plus one beat per simulated hardship, that its length is within `MAX_SECONDS` and equals `EonFilm.length_of`, that the clock shows, that the film ends on the four dials, that Replay restarts it and skip ends it, that the sidebar holds no planet milestone and no replay button, and that Y and L open the record and the chronicles and nothing planetary.
- Frame times while the film plays (6 s, vsync off, High, 1920×1080): mean 4.2 to 4.5 ms (224 to 238 fps), 1% low 103 to 123 fps across the five worlds, worst frame 24 to 32 ms. That clears the 2 fps 1% low bar against any base; no base run was made.
- Not done: the labels-off review with someone who has not read the design notes; a volcanic world captured in game; the bounds-checked native subset and the launcher stage were skipped locally (CI runs them); pause and skip were exercised in the flow test, while save and reopen during the film are covered by the native save test, not by the interface.

## Next film work

More milestones (complex life, an ice age, a mass extinction) need a simulated cause and age; then a hardship beat could say when. A hardship map layer on the globe during its beat would show the survey itself. The survey reads a tidally locked world's climate from "seasonal" swing, which is odd for a locked planet; that belongs to a hardship measurement change.
