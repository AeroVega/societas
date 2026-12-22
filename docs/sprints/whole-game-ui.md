# Whole-game UI

**Status: stage 1 of 2, waiting for the owner's approval.** Stage 1 is a playable slice of Chronicles. Stage 2, the rollout to the rest of the game, has not begun.

The goal: look at the world, know where you are and what you can do next, then see what your choice meant without hunting for the right menu.

## Play the slice

```powershell
git lfs pull
tools/whole-game-ui.ps1          # builds, then opens the save paused over Hilim
tools/whole-game-ui.ps1 -Check   # plays the journey by itself; captures go to build/whole-game-ui/
```

The save is [peoples_apart_y1100.societas](peoples-you-can-tell-apart/peoples_apart_y1100.societas) (seed 22, year 1101 on screen, 330 Mana, 0 Acumen). It is only read. Anything you save goes to the tool runs' own folder, `user://tool_saves`.

1. **The town.** Click **Hilim**, the town in the middle of the screen under the sun badge. Its page says what is wrong, what it lacks, who it trades with, and what you can do there with the price beside each.
2. **The route.** Under **Who they trade with**, choose **Hadi**. The page shows what goes each way, how much is lost, and what the route is to each end. **Follow the cargo** rides along it; **Return to your view** puts the camera back. **Visit Hadi** opens the partner. Step back with the link at the top left, `Esc` or the mouse's back button: each step returns to the page and the view you left.
3. **The change.** On Hilim's page choose **Enrich the soil** (10 Mana). The plan shows now and after, who it touches, what the game will look for, and what you have left. **Spend 10 Mana** confirms; **Don't** or `Esc` costs nothing. The change is then followed on the **Generations** page, which the top bar opens at any time and which counts the seasons left. **Let time run until it shows** stops when it is judged.
4. **The generation.** When it holds, **Let 30 years pass**. The report has three parts: what your change did (judged by the game), Hilim then and now (measured, not explained), and what else happened (seen, not judged). **Visit** goes to a consequence, and Back returns to the report.

## What was wrong

Read from the code and from [the old town card](whole-game-ui/before-town.jpg), [route card](whole-game-ui/before-route.jpg) and [resource editor](whole-game-ui/before-resources.jpg) over the same save.

- Clicking a town opened its *people's* card. Nothing opened a town, so its needs, trade and possible changes sat in three places.
- A route, the resource editor, Generations and Acumen each had a panel, a position and a way to close. None led back to the one before.
- The editor asked which resource to change before saying what the place lacked.
- A watch lived in a panel the player had to know about, and the jump was a button in it.
- After a jump, judged results and things that merely happened were listed together.
- Clicking where a route crosses a river opened the river gauge, although the tip under the pointer named the route.

## The direction

- **The map is the main view.** One bar holds the mode, Mana and Acumen, time, and the ways in to everything else.
- **One workspace, on the right.** It follows the selection, and remembers the pages behind it with the view each was read from.
- **A page is laid out for its task.** A place reads as trouble, needs, trade and actions; a route as two ends with goods between them; a plan as now and after; a report as a table of two years.
- **Amber means the next step or the selection.** Violet is Mana, gold is Acumen; green and red are gain and loss, always with a word.
- **Say how a thing is known.** A watch compares with the day the player acted, except weather, which is compared with the same seasons without it. Each page says which.

Type is Alegreya Sans, with Alegreya Italic for what people say (both under the SIL Open Font License, in `game/assets/fonts/`).

## How it is built

The shell is in [`game/scripts/ui/shell/`](../../game/scripts/ui/shell/): [`game_shell.gd`](../../game/scripts/ui/shell/game_shell.gd) (bar, workspace, trail, map marks), `shell_theme.gd`, `shell_page.gd` (the parts pages are made of) and one file per page. It reads live simulation data and calls the commands the old interface calls. No rule, price, mode restriction or save field changed, and there are no C++ changes. It runs only in Chronicles; Part One, Sandbox and Classic keep their interface. In Chronicles, the powers, map layers, Record, Acumen and other older panels open from the bar.

| Town | Route | Plan |
|---|---|---|
| ![Hilim's page](whole-game-ui/after-town.jpg) | ![The route](whole-game-ui/after-route.jpg) | ![The plan](whole-game-ui/after-plan.jpg) |

| Watch | Held | Report | Visit |
|---|---|---|---|
| ![The watch](whole-game-ui/after-watch.jpg) | ![It held](whole-game-ui/after-held.jpg) | ![The report](whole-game-ui/after-report.jpg) | ![A consequence](whole-game-ui/after-consequence.jpg) |

At 1280 × 720: [Hilim's page](whole-game-ui/after-town-1280x720.jpg). The route tip in some captures is the computer's own pointer resting on the map.

## Checks

Run on Windows 11, Radeon RX 9070 XT, Godot 4.8, December 2026.

| Check | Result |
|---|---|
| The journey, with real clicks ([`slice_shots.gd`](../../game/scripts/slice_shots.gd)) | 0 failed at 1920 × 1080, 1280 × 720, and 1920 × 1080 at 125% interface scale |
| Flow test (`--flow --settle=10`) | Pass, 376 checks, including new ones for the shell and for Sandbox keeping its interface |
| Smoke test | Pass |
| Documentation links | Pass |
| The shell's own frame work | 0.02 ms a frame on average, 0.31 ms at most, over 300 paused frames |
| Native tests | Not run here: no C++ changed. CI runs them |

Failures on the way: the first journeys missed the town because its site had no height until its models were drawn. A later one found that a click on a route could select the river under it; the click now opens the route the tip names. The first full flow run failed one check, which forbids scripts from reading key codes; Backspace as a second Back key was removed.

In the journey, richer soil at Hilim held (grain 10,573 to 14,474 a year). Over the 30 years that followed Hilim went from 9,293 to 11,983 people and stopped buying timber.

## Still rough

- **Older panels keep the old look and font**: Record, Acumen, Challenges, Carry the Flame, weather history, the ledger, news, tips, map labels and the war notice.
- **Two names for one place.** Pages use the town's name; news, tips and some voices use its valley's.
- **Lit routes.** Pointing at another route puts out the selected one's light until the pointer leaves.
- **Then-and-now figures last for the session.** They are not saved, so a jump reported after a reload has no table.
- **Powers cover the workspace** on windows narrower than 1,860 px.
- **Some of the core's own lines read poorly**, such as "0% of the salt we make goes to Dibish" and notices that say "open Generations".
- **Tested on one save and one kind of change.** Other changes use the same pages but were not played through.

## Stage 2, if approved

Move Part One, emergence and the choice of mode, Sandbox, and the rest of Chronicles into the shell; retire the panels it replaces; add tests, a final playtest checklist, and before and after captures. The same pull request carries it, and the owner merges it.
