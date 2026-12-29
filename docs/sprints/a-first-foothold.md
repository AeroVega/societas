# A First Foothold

[Before, 8 seconds](a-first-foothold/before.mp4) · [Guided, 26 seconds](a-first-foothold/after.mp4) · [December 29 plan](december-29-blind-playtest-plan.md)

The clips sample the two openings and the guided actions at six frames per second, with waits and scene transitions cut. Both use New Game, seed 1. The guided player edits the land before founding a community, so the two histories differ. Use these for legibility, not for comparing frame times.

## What to try

On a new profile, turn the globe, zoom, choose Raise and lift some land. Read the two district samples and inspect the site. The top bar still opens the full workspace. In Chronicles, visit the suggested community, read its food outlook and preview rain. Decide whether the forecast justifies spending Mana. Cast on the regular power page and follow the next food count, or skip to save the Mana. Help offers Replay guide. Pause guide leaves ordinary time controls alone.

Profiles with existing saves and no guide history keep the full opening. Checkpoints live in settings, separate from world saves. Loading after zoom returns to choosing a tool. Brushes, unsent forecasts and district samples are transient. A paid cast resumes only from a matching trace in the loaded world. No change to pricing, rewards, simulation or save format.

## Windows verification

Main at start was `9e3f383e`. The clean Windows build stamp was `00cbd52`, Godot 4.8, Vulkan Forward+, Radeon RX 9070 XT. The final export used `tools/export-playtest.ps1 -NoBuild -NewGameOnly` after rebuilding the extension. The review copy in `build/foothold` matches the tested executable, pack and DLL by SHA-256 and has a separate profile prepared with graphics caches only. Keep the folder together, including `override.cfg`.

A disposable SceneTree driver launched the exported executable with a fresh custom user directory. It clicked New Game, Create planet, skipped formation, paused and resumed the guide, skipped and replayed through Help, turned and zoomed. The cue followed a change to F10 at 135% text. Loading the new Globe slot restored the Raise step. The stroke lifted a district from 55 to 295 m. Annual readings went from 23.5 to 22.0 °C and 169 to 168 mm of rain. The potential habitat stayed hot desert.

The driver inspected the site, clicked through the start picker, skipped to first people, named them and picked Chronicles. It skipped and replayed, visited Ollauto and previewed rain. The guide advised saving Mana because the local forecast was small. The test deliberately cast for 10.2 Mana. Loading the Rain slot resumed at the count. After one season Ollauto had gained 4.90 person-months of food, all communities together 11.05 gained and 0 lost so far. An earlier run showed a local loss. Both completed checkpoints survived rereading settings. Slot save/load used the game's methods directly.

## Checks and limits

- A separate no-argument launch of `Societas.exe` used window-directed Enter, Escape, E and Page Up input. The clean profile with warm graphics caches wrote `guide_world=2` and exited 0.
- Opening passed in 47 s with zero orphan nodes across repeated openings. Flow passed in 247 s, including the added guide checks. Both preceded the last preview wording, threshold sharing and overlay guards. Final script check loaded 163 scripts and smoke passed in 10 s. Some runs shared CPU time with other work. No stage flagged SLOW.
- The first export rejected a cached DLL timestamp. Relinking without the cache resolved it. The first new test had a duplicate variable, corrected before the passing runs. An early capture exposed a stretched panel, corrected and checked at both text sizes.
- Headless shutdown logged 58 ObjectDB instances, 14 canvas items, texture and font RIDs and one retained resource after flow, and 15 instances after smoke. [Earlier testing](first-player-residual-risk.md) also found headless shutdown leaks. The exported walkthrough logged the Mailbox fallback to Enabled and no shutdown leaks.
- These checks cover an automated route on one display. Another blind session is needed to judge understanding. Small windows at maximum scale, assistive technology, every start preset and every interrupted save state remain unverified. No native simulation changes or local native suite run.
